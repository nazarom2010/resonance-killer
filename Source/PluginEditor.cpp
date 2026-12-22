#include "PluginEditor.h"

namespace {
const juce::Colour bg { 0xff101116 }, panel { 0xff191b23 }, accent { 0xffb6ff3b }, muted { 0xff777d8d };
void styleSlider(juce::Slider& s, const juce::String& suffix = {})
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 22);
    s.setTextValueSuffix(suffix);
    s.setColour(juce::Slider::rotarySliderFillColourId, accent);
    s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff343744));
    s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour(juce::Slider::textBoxBackgroundColourId, panel);
}
}

ResonanceKillerAudioProcessorEditor::ResonanceKillerAudioProcessorEditor(ResonanceKillerAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(760, 510);
    title.setText("RESONANCE KILLER", juce::dontSendNotification);
    title.setFont(juce::Font(27.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, juce::Colours::white);
    subtitle.setText("INTELLIGENT DYNAMIC RESONANCE SUPPRESSION", juce::dontSendNotification);
    subtitle.setFont(juce::Font(10.0f, juce::Font::bold));
    subtitle.setColour(juce::Label::textColourId, muted);
    status.setJustificationType(juce::Justification::centredRight);
    status.setColour(juce::Label::textColourId, accent);
    addAndMakeVisible(title); addAndMakeVisible(subtitle); addAndMakeVisible(status);

    std::array<juce::Slider*, 5> sliders { &amount, &sensitivity, &sharpness, &maxCuts, &mix };
    std::array<juce::String, 5> ids { "amount", "sensitivity", "sharpness", "maxCuts", "mix" };
    std::array<juce::String, 5> suffixes { "%", "", "", "", "%" };
    for (size_t i = 0; i < sliders.size(); ++i) {
        styleSlider(*sliders[i], suffixes[i]);
        addAndMakeVisible(*sliders[i]);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters, ids[i], *sliders[i]);
    }
    amount.setName("AMOUNT"); sensitivity.setName("SENSITIVITY"); sharpness.setName("SHARPNESS");
    maxCuts.setName("MAX CUTS"); mix.setName("MIX");
    startTimerHz(20);
}

void ResonanceKillerAudioProcessorEditor::timerCallback()
{
    audioProcessor.copySpectrum(spectrum.data(), (int)spectrum.size());
    status.setText(juce::String(audioProcessor.getActiveCuts()) + " ACTIVE CUTS   •   AVG -" +
                   juce::String(audioProcessor.getReductionDb(), 1) + " dB", juce::dontSendNotification);
    repaint();
}

void ResonanceKillerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bg);
    g.setColour(accent); g.fillRoundedRectangle(24, 22, 4, 42, 2.0f);
    g.setColour(panel); g.fillRoundedRectangle(24, 92, 712, 238, 14.0f);
    g.setColour(juce::Colour(0xff272a35));
    for (int i = 0; i < 5; ++i) g.drawHorizontalLine(126 + i * 37, 42.0f, 718.0f);
    for (int i = 0; i < 9; ++i) g.drawVerticalLine(42 + i * 84, 112.0f, 310.0f);
    juce::Path path;
    for (int i = 0; i < (int)spectrum.size(); ++i) {
        const float x = 42.0f + (float)i / 127.0f * 676.0f;
        const float y = 306.0f - spectrum[(size_t)i] * 172.0f;
        if (i == 0) path.startNewSubPath(x, y); else path.lineTo(x, y);
    }
    g.setColour(accent.withAlpha(0.12f));
    auto fill = path; fill.lineTo(718, 310); fill.lineTo(42, 310); fill.closeSubPath(); g.fillPath(fill);
    g.setColour(accent); g.strokePath(path, juce::PathStrokeType(2.0f));
    g.setColour(juce::Colours::white); g.setFont(11.0f);
    g.drawText("LIVE SPECTRUM  •  AUTOMATIC PEAK TRACKING", 42, 102, 400, 18, juce::Justification::left);
    g.setColour(muted); g.setFont(10.0f);
    g.drawText("90 Hz", 42, 312, 50, 14); g.drawText("1 kHz", 350, 312, 50, 14);
    g.drawText("10 kHz", 670, 312, 50, 14, juce::Justification::right);
    g.setColour(panel); g.fillRoundedRectangle(24, 352, 712, 134, 14.0f);
    g.setColour(muted); g.setFont(10.5f);
    g.drawText("SUPPRESSION CONTROLS", 42, 362, 300, 18, juce::Justification::left);
    std::array<juce::Slider*, 5> sliders { &amount, &sensitivity, &sharpness, &maxCuts, &mix };
    std::array<juce::String, 5> names { "AMOUNT", "SENSITIVITY", "SHARPNESS", "MAX CUTS", "MIX" };
    for (size_t i = 0; i < sliders.size(); ++i) {
        g.setColour(juce::Colours::white);
        g.setFont(10.0f);
        g.drawText(names[i], 38 + (int)i * 140, 384, 120, 14, juce::Justification::centred);
    }
}

void ResonanceKillerAudioProcessorEditor::resized()
{
    title.setBounds(40, 20, 390, 34);
    subtitle.setBounds(42, 55, 400, 20);
    status.setBounds(430, 35, 290, 22);
    std::array<juce::Slider*, 5> sliders { &amount, &sensitivity, &sharpness, &maxCuts, &mix };
    for (size_t i = 0; i < sliders.size(); ++i)
        sliders[i]->setBounds(35 + (int)i * 140, 398, 126, 82);
}
