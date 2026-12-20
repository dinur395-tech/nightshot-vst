#include "PluginEditor.h"
#include <cmath>

static const juce::Colour bgColour      { 0xff100420 };
static const juce::Colour panelColour   { 0xff1d0a3a };
static const juce::Colour purple        { 0xffaa5aff };
static const juce::Colour lightPurple   { 0xffc896ff };
static const juce::Colour orange        { 0xffffaa3c };
static const juce::Colour textColour    { 0xfffaf5ff };

NightshotLookAndFeel::NightshotLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, textColour);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, textColour);
    setColour (juce::TextButton::textColourOnId, textColour);
}

void NightshotLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    auto centre = bounds.getCentre();
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    g.setColour (panelColour);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    g.setColour (purple);
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 3.0f);

    // Value arc
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f, 0.0f,
                       rotaryStartAngle, rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle), true);
    g.setColour (lightPurple);
    g.strokePath (arc, juce::PathStrokeType (3.5f));

    // Pointer
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    juce::Point<float> tip (centre.x + std::sin (angle) * (radius - 12.0f),
                            centre.y - std::cos (angle) * (radius - 12.0f));
    g.setColour (orange);
    g.drawLine ({ centre, tip }, 5.0f);
    g.fillEllipse (centre.x - 6.0f, centre.y - 6.0f, 12.0f, 12.0f);
}

void NightshotLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                 bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? purple.darker (0.2f) : highlighted ? juce::Colour (0xff5a23a0) : panelColour);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (purple);
    g.drawRoundedRectangle (bounds, 10.0f, 1.5f);
}

NightshotAudioProcessorEditor::NightshotAudioProcessorEditor (NightshotAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);
    const char* macroIds[5]   = { "dark", "speed", "chaos", "hard", "mix" };
    const char* macroNames[5] = { "DARK", "SPEED", "CHAOS", "HARD", "MIX" };
    for (int i = 0; i < 5; ++i) setupKnob (macroKnobs[(size_t) i], macroIds[i], macroNames[i]);

    const char* fxIds[6]   = { "delay", "reverb", "stutter", "buildup", "reverse", "chop" };
    const char* fxNames[6] = { "DELAY", "REVERB", "STUTTER", "BUILD-UP", "REVERSE", "CHOP" };
    for (int i = 0; i < 6; ++i) setupKnob (fxKnobs[(size_t) i], fxIds[i], fxNames[i]);

    const char* presets[6] = { "Dark Trap", "Half Time", "Chaos", "Build-Up Drop", "Reverse Void", "Hard 808" };
    for (int i = 0; i < 6; ++i)
    {
        presetButtons[(size_t) i].setButtonText (presets[i]);
        presetButtons[(size_t) i].onClick = [this, i] { processor.applyPreset (i); };
        addAndMakeVisible (presetButtons[(size_t) i]);
    }
    setSize (940, 600);
}

NightshotAudioProcessorEditor::~NightshotAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void NightshotAudioProcessorEditor::setupKnob (Knob& knob, const char* paramId, const char* name)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
    knob.slider.setNumDecimalPlacesToDisplay (0);
    addAndMakeVisible (knob.slider);
    knob.label.setText (name, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, textColour);
    knob.label.setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    addAndMakeVisible (knob.label);
    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, paramId, knob.slider);
}

void NightshotAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);
    auto bounds = getLocalBounds().toFloat().reduced (14.0f);
    g.setColour (purple);
    g.drawRoundedRectangle (bounds, 24.0f, 2.5f);

    g.setColour (textColour);
    g.setFont (juce::Font (juce::FontOptions (46.0f, juce::Font::bold)));
    g.drawText ("NIGHTSHOT", 40, 26, 500, 56, juce::Justification::centredLeft);
    g.setColour (lightPurple);
    g.setFont (juce::Font (juce::FontOptions (19.0f, juce::Font::bold)));
    g.drawText ("LOOP MANGLER  •  by D1NUBEATS", 42, 86, 500, 26, juce::Justification::centredLeft);
    g.drawText ("FX", 42, 372, 100, 24, juce::Justification::centredLeft);
}

void NightshotAudioProcessorEditor::resized()
{
    // Macro row: 5 big knobs
    for (int i = 0; i < 5; ++i)
    {
        int x = 50 + i * 172;
        macroKnobs[(size_t) i].slider.setBounds (x, 128, 140, 160);
        macroKnobs[(size_t) i].label.setBounds (x, 292, 140, 24);
    }
    // FX row: 6 smaller knobs
    for (int i = 0; i < 6; ++i)
    {
        int x = 40 + i * 148;
        fxKnobs[(size_t) i].slider.setBounds (x, 398, 116, 128);
        fxKnobs[(size_t) i].label.setBounds (x - 8, 530, 132, 22);
    }
    // Preset buttons are placed in paint area below via overlay at bottom:
    // (kept inside window by shrinking FX labels area)
    for (int i = 0; i < 6; ++i)
        presetButtons[(size_t) i].setBounds (40 + i * 148, 556, 136, 34);
}
