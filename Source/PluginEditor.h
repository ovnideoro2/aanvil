// SPDX-License-Identifier: GPL-3.0-only
// La interfaz lee skins/TUI.json y arma cada control con sus imagenes.
#pragma once

#include "PluginProcessor.h"

class SkinItem;
class PresetModule;
class PresetPanel;
class PanelView;

// botones oscuros con relieve (barra de arriba y panel de presets)
class AnvilLaf : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
};

class AnvilEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnvilEditor(AnvilProcessor&);
    ~AnvilEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void showBubble(SkinItem&);
    void hideBubble() {}
    void openPresets();
    void closePresets();

private:
    void timerCallback() override;
    void buildPages();
    void updateReadout();
    void showPage(int);

    static constexpr int kW = 1280, kH = 628, kBar = 36, kFoot = 44, kTotalH = kH + kBar + kFoot;
    static constexpr int kViewW = 1312, kViewH = 762;   // tamano de la foto del diseno

    AnvilProcessor& proc_;
    juce::Component content_;
    juce::OwnedArray<juce::TextButton> tabs_;
    juce::OwnedArray<juce::Component> pages_;
    juce::OwnedArray<SkinItem> items_;
    juce::Label readout_;                 // valor de la perilla tocada, arriba a la derecha
    int readoutParam_ = -1;
    juce::Image chassis_, header_;
    PanelView* panelView_ = nullptr;
    PanelView* seqView_ = nullptr;
    AnvilLaf laf_;
    std::unique_ptr<PresetModule> preset_;
    std::unique_ptr<PresetPanel> panel_;
    float savedScale_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnvilEditor)
};
