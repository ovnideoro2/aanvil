// SPDX-License-Identifier: GPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace anvil;

namespace {
// parametros que no existen en el host: el programa (va por la API de programas) y la luz del paso
bool isInternal(int i) { return i == kProgram || i == kProgramView || i == kStepView; }

juce::File zoomFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Anvil").getChildFile("zoom.txt");
}
}

AnvilProcessor::AnvilProcessor()
    : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int k = 0; k < getNumPrograms(); ++k) programs_.push_back(programValues(k, defs_));

    for (int i = 0; i < kNumParams; ++i)
    {
        if (isInternal(i)) continue;
        const auto& d = defs_[(size_t)i];
        const juce::ParameterID id{d.idStr, 1};
        const juce::String name(d.name);
        juce::RangedAudioParameter* p = nullptr;
        if (d.isBool)
            p = new juce::AudioParameterBool(id, name, d.def > 0.5f);
        else if (!d.choices.empty())
        {
            juce::StringArray items;
            for (const auto& c : d.choices) items.add(c);
            p = new juce::AudioParameterChoice(id, name, items, (int)d.def);
        }
        else
        {
            juce::NormalisableRange<float> range(d.min, d.max);
            if (d.isLog)
                range = juce::NormalisableRange<float>(d.min, d.max,
                    [](float lo, float hi, float n) { return lo * std::pow(hi / lo, n); },
                    [](float lo, float hi, float v) { return std::log(v / lo) / std::log(hi / lo); });
            p = new juce::AudioParameterFloat(id, name, range, d.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                        [this, i](float v, int) { return formatPlain(i, v); }));
        }
        params_[(size_t)i] = p;
        addParameter(p);
    }

    loadProgram(0);
    uiScale = juce::jlimit(0.5f, 2.0f, zoomFile().existsAsFile() ? zoomFile().loadFileAsString().getFloatValue() : 1.0f);
}

const juce::String AnvilProcessor::getProgramName(int i)
{
    return juce::isPositiveAndBelow(i, getNumPrograms()) ? factoryPrograms()[(size_t)i].name : "";
}

void AnvilProcessor::loadProgram(int k)
{
    if (!juce::isPositiveAndBelow(k, getNumPrograms())) return;
    program_ = k;
    for (int i = 0; i < kNumParams; ++i)
    {
        // como el original: el programa no toca el transporte, el reloj ni el modo de notas
        if (isInternal(i) || i == kTrigger || i == kRun || i == kAdvance || i == kClock || i == kNoteMode) continue;
        auto* p = params_[(size_t)i];
        const float n = p->convertTo0to1(programs_[(size_t)k][(size_t)i]);
        if (std::abs(p->getValue() - n) > 1.0e-6f) p->setValueNotifyingHost(n);
    }
    resetTranspose_ = true;
}

float AnvilProcessor::plain(int i) const
{
    if (i == kProgram || i == kProgramView) return (float)program_.load();
    if (i == kStepView) return (float)step_.load();
    auto* p = params_[(size_t)i];
    return p->convertFrom0to1(p->getValue());
}

Values AnvilProcessor::values() const
{
    Values v{};
    for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = plain(i);
    return v;
}

float AnvilProcessor::normalised(int i) const
{
    if (params_[(size_t)i] != nullptr) return params_[(size_t)i]->getValue();
    return plain(i) / (float)juce::jmax(1, numChoices(i) - 1);
}

int AnvilProcessor::choiceIndex(int i) const { return juce::roundToInt(plain(i)); }

juce::String AnvilProcessor::valueText(int i) const { return formatPlain(i, plain(i)); }

juce::String AnvilProcessor::formatPlain(int i, float v) const
{
    const auto& d = defs_[(size_t)i];
    if (d.isBool) return v > 0.5f ? "On" : "Off";
    if (!d.choices.empty()) return d.choices[(size_t)juce::jlimit(0, (int)d.choices.size() - 1, juce::roundToInt(v))];

    auto hz = [](float f) {
        if (f >= 1000.0f) return juce::String(f / 1000.0f, 2) + " kHz";
        return juce::String(f, f >= 100.0f ? 0 : f >= 10.0f ? 1 : 2) + " Hz";
    };
    if (i >= kPitch1 && i < kPitch1 + kSteps)
    {
        const float oct = v * 0.01f * kRangeOct[juce::jlimit(0, 2, choiceIndex(kRange))];
        if (choiceIndex(kQuantize) == 1)
        {
            const int st = juce::roundToInt(oct * 12.0f);
            return (st >= 0 ? "+" : "") + juce::String(st) + " st";
        }
        return (oct >= 0 ? "+" : "") + juce::String(oct, 2) + " oct";
    }
    if (i >= kFxBase && ((i - kFxBase) % 5 == kFxP1 || (i - kFxBase) % 5 == kFxP2))
    {
        char b[32] = {};
        anvfx::fxParamText(choiceIndex(fxParam((i - kFxBase) / 5, kFxType)), (i - kFxBase) % 5 - kFxP1, v * 0.01f, b, sizeof b);
        return b;
    }
    switch (i)
    {
        case kV1Freq: case kV2Freq: return hz(kBaseHz * std::exp2(v));
        case kCutoff: return hz(cutoffHz(v * 0.01f));
        case kVcoDecay: case kVcfDecay: case kVcaDecay:
        {
            const float s = decayTime(v * 0.01f);
            return s < 1.0f ? juce::String(juce::roundToInt(s * 1000.0f)) + " ms" : juce::String(s, 2) + " s";
        }
        case kTempo: return juce::String(juce::roundToInt(v)) + " BPM";
        default: break;
    }
    return juce::String(juce::roundToInt(v)) + d.unit;
}

bool AnvilProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AnvilProcessor::prepareToPlay(double sampleRate, int maxBlock)
{
    sr_ = sampleRate;
    left_.assign((size_t)juce::jmax(1, maxBlock), 0.0f);
    right_ = left_;
    engine_->prepare(sampleRate);
}

void AnvilProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0 || buffer.getNumChannels() < 1) return;
    if ((int)left_.size() < n) { left_.resize((size_t)n); right_.resize((size_t)n); }

    const Values v = values();
    const Settings st = settingsFrom(v);
    Seq q = seqFrom(v);

    double bpm = 120.0;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto t = pos->getBpm(); t && *t > 1.0) bpm = *t;
            if (const auto ppq = pos->getPpqPosition()) { q.ppq = *ppq; q.ppqValid = true; }
            q.playing = pos->getIsPlaying();
        }
    q.ppqPerSample = bpm / 60.0 / sr_;

    if (resetTranspose_.exchange(false)) engine_->setTranspose(0.0f);
    engine_->setupFx(st, q.clock == ClockInt ? (double)q.bpm : bpm, n);

    const bool run = v[kRun] > 0.5f;
    if (run != runShown_) { engine_->setRun(run, q); runShown_ = run; }
    const uint32_t keys = keys_.exchange(0);
    if (keys & 1u) engine_->triggerStep(q);
    if (keys & 2u) engine_->advance(q);

    auto handle = [&](const juce::MidiMessage& m) {
        if (m.isNoteOn())
        {
            const float vel = m.getFloatVelocity();
            if (q.clock == ClockNotes) { engine_->setTranspose(0.0f); engine_->advance(q, vel); }
            else if (asInt(v, kNoteMode) == 1) engine_->playStep(((m.getNoteNumber() - 36) % kSteps + kSteps) % kSteps, q, vel);
            else engine_->playNote((float)(m.getNoteNumber() - 60), vel);
        }
        else if (m.isProgramChange()) setCurrentProgram(m.getProgramChangeNumber());
    };

    const double ppq0 = q.ppq;
    int pos = 0;
    auto renderTo = [&](int at) {
        if (at <= pos) return;
        q.ppq = ppq0 + q.ppqPerSample * pos;
        engine_->render(st, q, left_.data() + pos, right_.data() + pos, at - pos);
        pos = at;
    };
    for (const auto meta : midi)
    {
        renderTo(juce::jlimit(pos, n, meta.samplePosition));
        q.ppq = ppq0 + q.ppqPerSample * pos;
        handle(meta.getMessage());
    }
    renderTo(n);

    for (int i = 0; i < n; ++i)
        if (!std::isfinite(left_[(size_t)i]) || !std::isfinite(right_[(size_t)i]))
        {
            engine_->reset();
            std::fill(left_.begin(), left_.end(), 0.0f);
            std::fill(right_.begin(), right_.end(), 0.0f);
            break;
        }

    if (buffer.getNumChannels() > 1)
    {
        buffer.copyFrom(0, 0, left_.data(), n);
        buffer.copyFrom(1, 0, right_.data(), n);
    }
    else
        for (int i = 0; i < n; ++i) buffer.setSample(0, i, 0.5f * (left_[(size_t)i] + right_[(size_t)i]));

    step_ = engine_->step();
    // un cable a PLAY/STOP puede arrancar o frenar el secuenciador: la tecla lo sigue
    if (engine_->running() != runShown_)
    {
        runShown_ = engine_->running();
        params_[kRun]->setValueNotifyingHost(runShown_ ? 1.0f : 0.0f);
    }
}

void AnvilProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    juce::XmlElement xml("ANVIL");
    xml.setAttribute("program", program_.load());
    xml.setAttribute("page", uiPage);
    for (int i = 0; i < kNumParams; ++i)
        if (params_[(size_t)i] != nullptr && i != kTrigger && i != kAdvance)
            xml.setAttribute(juce::String(defs_[(size_t)i].idStr), (double)params_[(size_t)i]->getValue());
    copyXmlToBinary(xml, dest);
}

void AnvilProcessor::setStateInformation(const void* data, int size)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName("ANVIL")) return;
    program_ = juce::jlimit(0, getNumPrograms() - 1, xml->getIntAttribute("program"));
    uiPage = juce::jlimit(0, 5, xml->getIntAttribute("page"));
    for (int i = 0; i < kNumParams; ++i)
    {
        const juce::String id(defs_[(size_t)i].idStr);
        if (params_[(size_t)i] != nullptr && xml->hasAttribute(id))
            params_[(size_t)i]->setValueNotifyingHost((float)xml->getDoubleAttribute(id));
    }
}

juce::AudioProcessorEditor* AnvilProcessor::createEditor() { return new AnvilEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AnvilProcessor(); }
