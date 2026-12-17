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
    void setCurrentProgram(int i) override { if (i != program_.load() || kind_.load() != 0) loadProgram(i); }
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

    // ---- presets de usuario (128 memorias) + exportar / importar JSON
    static constexpr int kUserSlots = 128;
    int currentKind() const { return kind_.load(); }          // 0 = fabrica, 1 = usuario
    int currentUserSlot() const { return userIdx_.load(); }
    juce::String currentName();
    void stepPreset(int dir);                                 // fabrica y usuario, en orden
    bool userUsed(int slot) const;
    juce::String userName(int slot) const;
    void saveUser(int slot, const juce::String& name);
    bool loadUser(int slot);
    void clearUser(int slot);
    int firstFreeUser() const;
    juce::String exportBank() const;
    juce::String exportPreset(int kind, int index) const;     // "" si esta vacio
    int importBank(const juce::String& json);                 // cuantas memorias entraron

    float uiScale = 1.0f;                           // zoom de la ventana
    int uiPage = 0;

private:
    juce::var snapshot(const juce::String& name) const;
    void applySnapshot(const juce::var& preset);
    juce::File libraryFile() const;
    void saveLibraryToDisk() const;
    void loadLibraryFromDisk();
    bool userUsedLocked(int slot) const;
    juce::var userLib_;
    mutable juce::CriticalSection libLock_;
    std::atomic<int> kind_{0}, userIdx_{0};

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
