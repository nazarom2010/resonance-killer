#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class ResonanceKillerAudioProcessor : public juce::AudioProcessor
{
public:
    ResonanceKillerAudioProcessor();
    ~ResonanceKillerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;
    void copySpectrum(float* destination, int count) const;
    float getReductionDb() const { return reductionDb.load(); }
    int getActiveCuts() const { return activeCuts.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numCuts = 8;

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>:: hann, false };
    std::array<float, fftSize> analysisFifo {};
    std::array<float, fftSize * 2> fftData {};
    int fifoIndex = 0;
    int samplesSinceAnalysis = 0;

    struct Cut {
        float frequency = 1000.0f;
        float targetFrequency = 1000.0f;
        float gainDb = 0.0f;
        float targetGainDb = 0.0f;
        float q = 7.0f;
        std::array<juce::dsp::IIR::Filter<float>, 2> filters;
        std::array<juce::dsp::IIR::Coefficients<float>::Ptr, 2> coeffs;
    };
    std::array<Cut, numCuts> cuts;
    std::array<std::atomic<float>, 128> spectrum {};
    std::atomic<float> reductionDb { 0.0f };
    std::atomic<int> activeCuts { 0 };
    double currentSampleRate = 44100.0;
    int updateCounter = 0;
    juce::AudioBuffer<float> dryBuffer;

    void analyseFrame();
    void updateFilters();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ResonanceKillerAudioProcessor)
};
