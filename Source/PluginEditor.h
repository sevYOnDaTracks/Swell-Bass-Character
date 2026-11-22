#pragma once
#include "PluginProcessor.h"

class SwellLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SwellLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

// Toute l'interface, dessinée à la taille de base (BaseW x BaseH) puis mise à l'échelle par l'éditeur.
class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int BaseW = 920, BaseH = 600;

    MainView (SwellBassProcessor&, std::function<void (float)> setScale);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showSettings();
    void drawVisual (juce::Graphics&, juce::Rectangle<float>);
    void drawModes (juce::Graphics&);
    juce::Rectangle<float> modeCard (int i) const;

    SwellBassProcessor& proc;
    std::function<void (float)> setScale;
    SwellLookAndFeel lnf;
    juce::Image logo;

    juce::Slider knobs[4];
    juce::Label labels[4];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt[4];

    juce::TextButton listenBtn { "LISTEN" }, bypassBtn { "BYPASS" }, settingsBtn, presetBtn, autoBtn { "AUTO" };
    juce::String autoStatus; int autoStatusTicks = 0;
    void showPresets();
    void loadPreset (int);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt, bypassAtt;
    std::unique_ptr<swell::LicenceBadge> badge;

    juce::Rectangle<float> modesArea, visualArea, meterArea, knobArea;
    float level = 0.f, meter = 0.f, phase = 0.f;
    float bars[64] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};

class SwellBassEditor : public juce::AudioProcessorEditor
{
public:
    explicit SwellBassEditor (SwellBassProcessor&);
    void resized() override;

private:
    void applyScale (float s);
    SwellBassProcessor& proc;
    MainView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwellBassEditor)
};
