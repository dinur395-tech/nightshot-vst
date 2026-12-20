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

class NightshotAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit NightshotAudioProcessorEditor (NightshotAudioProcessor&);
    ~NightshotAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPreset (int index);

    NightshotAudioProcessor& processor;
    NightshotLookAndFeel lnf;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<Knob, 6> macroKnobs;   // 5 used
    std::array<Knob, 6> toneKnobs;
    std::array<Knob, 6> modKnobs;
    std::array<Knob, 6> fxKnobs;
    std::array<juce::TextButton, NightshotAudioProcessor::numPresets> presetButtons;
    void layoutKnobRow (std::array<Knob, 6>& knobs, int count,
                        juce::Rectangle<int> area, int knobSize);

    juce::TextButton prevPresetButton { "<" };
    juce::TextButton nextPresetButton { ">" };
    juce::TextButton randomButton { "RANDOM" };
    juce::Label presetNameLabel;
    int currentPreset = 0;

    // Meter display values with decay (editor-side smoothing)
    float dispIn = 0.0f, dispOut = 0.0f;
    juce::Rectangle<int> meterArea;

    void setupKnob (Knob& knob, const char* paramId, const char* name, bool orangeAccent);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NightshotAudioProcessorEditor)
};
