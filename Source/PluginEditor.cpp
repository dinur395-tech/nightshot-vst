#include "PluginEditor.h"
#include <cmath>

// Blood Red theme
static const juce::Colour bgTop       { 0xff1c0a0d };
static const juce::Colour bgBottom    { 0xff0a0507 };
static const juce::Colour panelColour { 0xff200f13 };
static const juce::Colour panelEdge   { 0xff4d222a };
static const juce::Colour red         { 0xffff2d3c };
static const juce::Colour orange      { 0xffff7a3c };
static const juce::Colour textColour  { 0xfff8ecec };
static const juce::Colour dimText     { 0xffb98f94 };
static const juce::Colour knobBody    { 0xff261419 };
static const juce::Colour arcTrack    { 0xff5a343c };

NightshotLookAndFeel::NightshotLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, dimText);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, textColour);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

void NightshotLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    auto centre = bounds.getCentre();
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const bool useOrange = slider.getProperties().getWithDefault ("orange", false);
    const auto accent = useOrange ? orange : red;

    // Arc track + value arc
    auto arcRadius = radius - 2.0f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (arcTrack);
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle,
                             rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle), true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // Knob body with subtle vertical gradient + rim
    auto bodyRadius = radius - 11.0f;
    juce::Rectangle<float> body (centre.x - bodyRadius, centre.y - bodyRadius,
                                 bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setGradientFill (juce::ColourGradient (knobBody.brighter (0.55f), centre.x, body.getY(),
                                             knobBody.darker (0.45f), centre.x, body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.drawEllipse (body, 1.5f);
    g.setColour (panelEdge.withAlpha (0.8f));
    g.drawEllipse (body.reduced (2.5f), 1.0f);

    // Pointer
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    juce::Point<float> inner (centre.x + std::sin (angle) * (bodyRadius - 14.0f),
                              centre.y - std::cos (angle) * (bodyRadius - 14.0f));
    juce::Point<float> tip (centre.x + std::sin (angle) * (bodyRadius - 4.0f),
                            centre.y - std::cos (angle) * (bodyRadius - 4.0f));
    g.setColour (accent);
    g.drawLine ({ inner, tip }, 4.5f);
}

void NightshotLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                 bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool isRandom = button.getProperties().getWithDefault ("random", false);
    const bool isActive = button.getToggleState();

    if (isRandom || isActive)
        g.setColour (down ? red.darker (0.25f) : highlighted ? red.brighter (0.15f) : red);
    else
        g.setColour (down ? panelColour.brighter (0.35f)
                          : highlighted ? panelColour.brighter (0.18f) : panelColour);
    g.fillRoundedRectangle (bounds, 9.0f);
    if (! isRandom && ! isActive)
    {
        g.setColour (panelEdge);
        g.drawRoundedRectangle (bounds, 9.0f, 1.2f);
    }
}

NightshotAudioProcessorEditor::NightshotAudioProcessorEditor (NightshotAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);

    const char* macroIds[5]   = { "dark", "speed", "chaos", "hard", "mix" };
    const char* macroNames[5] = { "DARK", "SPEED", "CHAOS", "HARD", "MIX" };
    for (int i = 0; i < 5; ++i) setupKnob (macroKnobs[(size_t) i], macroIds[i], macroNames[i], false);

    const char* toneIds[6]   = { "filter", "drive", "width", "gate", "pitch", "freeze" };
    const char* toneNames[6] = { "FILTER", "DRIVE", "WIDTH", "GATE", "PITCH", "FREEZE" };
    for (int i = 0; i < 6; ++i) setupKnob (toneKnobs[(size_t) i], toneIds[i], toneNames[i], true);

    const char* modIds[6]   = { "tremolo", "phaser", "sub", "air", "punch", "glue" };
    const char* modNames[6] = { "TREMOLO", "PHASER", "SUB", "AIR", "PUNCH", "GLUE" };
    for (int i = 0; i < 6; ++i) setupKnob (modKnobs[(size_t) i], modIds[i], modNames[i], true);

    const char* fxIds[6]   = { "delay", "reverb", "stutter", "buildup", "reverse", "chop" };
    const char* fxNames[6] = { "DELAY", "REVERB", "STUTTER", "BUILD-UP", "REVERSE", "CHOP" };
    for (int i = 0; i < 6; ++i) setupKnob (fxKnobs[(size_t) i], fxIds[i], fxNames[i], false);

    for (int i = 0; i < NightshotAudioProcessor::numPresets; ++i)
    {
        auto& b = presetButtons[(size_t) i];
        b.setButtonText (NightshotAudioProcessor::presetName (i));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (1001);
        b.onClick = [this, i] { showPreset (i); };
        addAndMakeVisible (b);
    }

    prevPresetButton.onClick = [this]
    {
        showPreset ((currentPreset + NightshotAudioProcessor::numPresets - 1)
                    % NightshotAudioProcessor::numPresets);
    };
    nextPresetButton.onClick = [this]
    {
        showPreset ((currentPreset + 1) % NightshotAudioProcessor::numPresets);
    };
    addAndMakeVisible (prevPresetButton);
    addAndMakeVisible (nextPresetButton);

    presetNameLabel.setJustificationType (juce::Justification::centred);
    presetNameLabel.setColour (juce::Label::textColourId, textColour);
    presetNameLabel.setFont (juce::Font (juce::FontOptions (19.0f, juce::Font::bold)));
    addAndMakeVisible (presetNameLabel);

    randomButton.getProperties().set ("random", true);
    randomButton.onClick = [this]
    {
        processor.randomize();
        presetNameLabel.setText ("Random", juce::dontSendNotification);
        for (auto& b : presetButtons) b.setToggleState (false, juce::dontSendNotification);
    };
    addAndMakeVisible (randomButton);

    showPreset (0);
    setSize (1180, 860);
    startTimerHz (30);
}

NightshotAudioProcessorEditor::~NightshotAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NightshotAudioProcessorEditor::showPreset (int index)
{
    currentPreset = index;
    processor.applyPreset (index);
    presetNameLabel.setText (NightshotAudioProcessor::presetName (index),
                             juce::dontSendNotification);
    for (int i = 0; i < NightshotAudioProcessor::numPresets; ++i)
        presetButtons[(size_t) i].setToggleState (i == index, juce::dontSendNotification);
}

void NightshotAudioProcessorEditor::setupKnob (Knob& knob, const char* paramId,
                                                const char* name, bool orangeAccent)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    knob.slider.setNumDecimalPlacesToDisplay (0);
    knob.slider.getProperties().set ("orange", orangeAccent);
    addAndMakeVisible (knob.slider);
    knob.label.setText (name, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, textColour);
    knob.label.setFont (juce::Font (juce::FontOptions (16.0f, juce::Font::bold)));
    addAndMakeVisible (knob.label);
    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, paramId, knob.slider);
}

void NightshotAudioProcessorEditor::timerCallback()
{
    dispIn  = juce::jmax (processor.meterIn.load(),  dispIn  * 0.88f);
    dispOut = juce::jmax (processor.meterOut.load(), dispOut * 0.88f);
    if (! meterArea.isEmpty())
        repaint (meterArea);
}

static void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const char* title)
{
    auto r = area.toFloat();
    g.setColour (panelColour);
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r, 16.0f, 1.2f);
    g.setColour (dimText);
    g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
    g.drawText (title, area.getX() + 24, area.getY() + 12, 320, 20,
                juce::Justification::centredLeft);
}

void NightshotAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f,
                                             bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    // Soft red glow top-left, orange glow bottom-right (like the mockup)
    g.setGradientFill (juce::ColourGradient (red.withAlpha (0.20f), 60.0f, 40.0f,
                                             juce::Colours::transparentBlack, 560.0f, 420.0f, true));
    g.fillRect (getLocalBounds());
    g.setGradientFill (juce::ColourGradient (orange.withAlpha (0.12f), (float) getWidth() - 60.0f,
                                             (float) getHeight() - 40.0f,
                                             juce::Colours::transparentBlack,
                                             (float) getWidth() - 560.0f, (float) getHeight() - 420.0f, true));
    g.fillRect (getLocalBounds());

    // Title (no subtitle, per user request)
    g.setColour (textColour);
    g.setFont (juce::Font (juce::FontOptions (52.0f, juce::Font::bold)));
    g.drawText ("V E N O M", 48, 26, 520, 64, juce::Justification::centredLeft);
    g.setColour (red);
    g.fillRect (48, 104, getWidth() - 96, 2);

    // Panels
    drawPanel (g, { 40, 122, 872, 208 }, "M A C R O");
    drawPanel (g, { 928, 122, 212, 208 }, "L E V E L");
    drawPanel (g, { 40, 342, 1100, 140 }, "T O N E");
    drawPanel (g, { 40, 494, 1100, 140 }, "M O D");
    drawPanel (g, { 40, 646, 1100, 140 }, "F X");

    // Meters IN / OUT
    const float levels[2] = { dispIn, dispOut };
    const char* names[2] = { "IN", "OUT" };
    for (int i = 0; i < 2; ++i)
    {
        auto bar = juce::Rectangle<int> (978 + i * 82, 162, 34, 122);
        g.setColour (juce::Colour (0xff120709));
        g.fillRoundedRectangle (bar.toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (bar.toFloat(), 6.0f, 1.0f);

        float lvl = juce::jlimit (0.0f, 1.0f, levels[i]);
        int fillH = (int) (bar.getHeight() * lvl);
        if (fillH > 0)
        {
            auto fill = bar.withTop (bar.getBottom() - fillH).reduced (3, 0);
            // segmented colour: orange low, yellow hot, red clip
            for (int yy = fill.getY(); yy < fill.getBottom(); ++yy)
            {
                float t = 1.0f - (float) (yy - bar.getY()) / (float) bar.getHeight();
                g.setColour (t > 0.88f ? red : t > 0.68f ? juce::Colour (0xffffc03c) : orange);
                g.fillRect (fill.getX(), yy, fill.getWidth(), 1);
            }
        }
        g.setColour (textColour);
        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.drawText (names[i], bar.getX() - 10, bar.getBottom() + 6, bar.getWidth() + 20, 20,
                    juce::Justification::centred);
    }
}

void NightshotAudioProcessorEditor::layoutKnobRow (std::array<Knob, 6>& knobs, int count,
                                                   juce::Rectangle<int> area, int knobSize)
{
    int cellW = area.getWidth() / count;
    for (int i = 0; i < count; ++i)
    {
        int cx = area.getX() + cellW * i + cellW / 2;
        knobs[(size_t) i].slider.setBounds (cx - knobSize / 2, area.getY(),
                                            knobSize, knobSize + 20);
        knobs[(size_t) i].label.setBounds (cx - cellW / 2, area.getY() + knobSize + 16,
                                           cellW, 22);
    }
}

void NightshotAudioProcessorEditor::resized()
{
    // Preset bar + RANDOM, top-right
    prevPresetButton.setBounds (640, 34, 44, 48);
    presetNameLabel.setBounds (688, 34, 232, 48);
    nextPresetButton.setBounds (924, 34, 44, 48);
    randomButton.setBounds (984, 34, 148, 48);

    meterArea = { 928, 122, 212, 208 };

    layoutKnobRow (macroKnobs, 5, { 64, 152, 824, 168 }, 118);
    layoutKnobRow (toneKnobs,  6, { 64, 370, 1052, 104 }, 78);
    layoutKnobRow (modKnobs,   6, { 64, 522, 1052, 104 }, 78);
    layoutKnobRow (fxKnobs,    6, { 64, 674, 1052, 104 }, 78);

    int bw = 104, gap = 6;
    int totalW = NightshotAudioProcessor::numPresets * bw
               + (NightshotAudioProcessor::numPresets - 1) * gap;
    int x0 = (getWidth() - totalW) / 2;
    for (int i = 0; i < NightshotAudioProcessor::numPresets; ++i)
        presetButtons[(size_t) i].setBounds (x0 + i * (bw + gap), 800, bw, 38);
}
