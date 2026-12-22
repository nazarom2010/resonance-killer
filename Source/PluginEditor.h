#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ResonanceKillerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanceKillerAudioProcessorEditor(ResonanceKillerAudioProcessor&);
    ~ResonanceKillerAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    ResonanceKillerAudioProcessor& audioProcessor;
    juce::Slider amount, sensitivity, sharpness, maxCuts, mix;
    juce::Label title, subtitle, status;
    juce::TextButton learnButton { "ANALYZE / LIVE" };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 5> attachments;
    std::array<float, 128> spectrum {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ResonanceKillerAudioProcessorEditor)
};
