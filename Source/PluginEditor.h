// SPDX-License-Identifier: GPL-3.0-only
// La interfaz lee skins/TUI.json y arma cada control con sus imagenes.
#pragma once

#include "PluginProcessor.h"

class SkinItem;
class PresetModule;
class PresetPanel;

class AnvilEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnvilEditor(AnvilProcessor&);
    ~AnvilEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void showBubble(SkinItem&);
    void hideBubble() { bubble_.setVisible(false); }
    void openPresets();
    void closePresets();

private:
    void timerCallback() override;
    void buildPages();
    void showPage(int);

    static constexpr int kW = 1280, kH = 628, kBar = 36;

    AnvilProcessor& proc_;
    juce::Component content_;
    juce::OwnedArray<juce::TextButton> tabs_;
    juce::OwnedArray<juce::Component> pages_;
    juce::OwnedArray<SkinItem> items_;
    juce::Label bubble_;
    juce::LookAndFeel_V4 laf_;
    std::unique_ptr<PresetModule> preset_;
    std::unique_ptr<PresetPanel> panel_;
    float savedScale_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnvilEditor)
};
