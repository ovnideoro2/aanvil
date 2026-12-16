// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Programs.h"

class AnvilProcessor : public juce::AudioProcessor
{
public:
    AnvilProcessor();

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    void reset() override { engine_->reset(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Anvil"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return (int)anvil::factoryPrograms().size(); }
    int getCurrentProgram() override { return program_.load(); }
    void setCurrentProgram(int i) override { if (i != program_.load()) loadProgram(i); }
    const juce::String getProgramName(int i) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- para la interfaz (indices = los del Anvil original)
    void loadProgram(int i);                        // carga aunque sea el mismo (volver al preset)
    juce::RangedAudioParameter* param(int i) const { return params_[(size_t)i]; }
    float normalised(int i) const;
    int choiceIndex(int i) const;
    int numChoices(int i) const { return (int)defs_[(size_t)i].choices.size(); }
    juce::String valueText(int i) const;
    juce::String paramName(int i) const { return defs_[(size_t)i].name; }
    void pressKey(int i) { keys_.fetch_or(i == anvil::kTrigger ? 1u : 2u); }

    float uiScale = 1.0f;                           // zoom de la ventana
    int uiPage = 0;

private:
    float plain(int i) const;
    anvil::Values values() const;
    juce::String formatPlain(int i, float v) const;

    const std::array<anvil::ParamDef, anvil::kNumParams> defs_ = anvil::makeParams();
    std::array<juce::RangedAudioParameter*, anvil::kNumParams> params_{};
    std::vector<anvil::Values> programs_;
    std::unique_ptr<anvil::Engine> engine_ = std::make_unique<anvil::Engine>();
    std::vector<float> left_, right_;
    double sr_ = 44100.0;
    bool runShown_ = true;
    std::atomic<int> program_{0}, step_{0};
    std::atomic<uint32_t> keys_{0};
    std::atomic<bool> resetTranspose_{false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnvilProcessor)
};
