#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class NightshotLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NightshotLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class NightshotAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NightshotAudioProcessorEditor (NightshotAudioProcessor&);
    ~NightshotAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    NightshotAudioProcessor& processor;
    NightshotLookAndFeel lnf;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<Knob, 5> macroKnobs;
    std::array<Knob, 6> fxKnobs;
    std::array<juce::TextButton, 6> presetButtons;

    void setupKnob (Knob& knob, const char* paramId, const char* name);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NightshotAudioProcessorEditor)
};
