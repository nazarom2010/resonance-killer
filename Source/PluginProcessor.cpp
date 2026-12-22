#include "PluginProcessor.h"
#include "PluginEditor.h"

ResonanceKillerAudioProcessor::ResonanceKillerAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanceKillerAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back(std::make_unique<AudioParameterFloat>("amount", "Amount", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 65.0f));
    p.push_back(std::make_unique<AudioParameterFloat>("sensitivity", "Sensitivity", NormalisableRange<float>(1.0f, 12.0f, 0.1f), 5.0f));
    p.push_back(std::make_unique<AudioParameterFloat>("sharpness", "Sharpness", NormalisableRange<float>(2.0f, 18.0f, 0.1f), 8.0f));
    p.push_back(std::make_unique<AudioParameterInt>("maxCuts", "Max Cuts", 1, 8, 6));
    p.push_back(std::make_unique<AudioParameterFloat>("mix", "Mix", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    return { p.begin(), p.end() };
}

bool ResonanceKillerAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    auto in = l.getMainInputChannelSet();
    auto out = l.getMainOutputChannelSet();
    return (in == out) && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ResonanceKillerAudioProcessor::prepareToPlay(double sr, int samplesPerBlock)
{
    currentSampleRate = sr;
    dryBuffer.setSize(2, juce::jmax(1, samplesPerBlock), false, true, true);
    fifoIndex = samplesSinceAnalysis = updateCounter = 0;
    analysisFifo.fill(0.0f);
    fftData.fill(0.0f);
    for (auto& c : cuts) {
        c.frequency = c.targetFrequency = 1000.0f;
        c.gainDb = c.targetGainDb = 0.0f;
        for (auto& f : c.filters) f.reset();
    }
    updateFilters();
}

void ResonanceKillerAudioProcessor::analyseFrame()
{
    std::copy(analysisFifo.begin(), analysisFifo.end(), fftData.begin());
    window.multiplyWithWindowingTable(fftData.data(), fftSize);
    fft.performFrequencyOnlyForwardTransform(fftData.data());

    constexpr int bins = fftSize / 2;
    std::array<float, bins> db {};
    for (int i = 1; i < bins; ++i) {
        const float mag = fftData[(size_t)i];
        db[(size_t)i] = juce::Decibels::gainToDecibels(mag / (float)fftSize, -120.0f);
    }

    for (int i = 0; i < 128; ++i) {
        const int bin = juce::jlimit(1, bins - 1, (int)std::round(std::pow((float)(i + 1) / 128.0f, 2.0f) * (bins - 1)));
        spectrum[(size_t)i].store(juce::jlimit(0.0f, 1.0f, (db[(size_t)bin] + 90.0f) / 75.0f), std::memory_order_relaxed);
    }

    const float sensitivity = parameters.getRawParameterValue("sensitivity")->load();
    const float amount = parameters.getRawParameterValue("amount")->load();
    const float sharpness = parameters.getRawParameterValue("sharpness")->load();
    const int maxAllowed = (int)parameters.getRawParameterValue("maxCuts")->load();

    struct Candidate { float hz, prominence; };
    std::array<Candidate, 256> candidates {};
    int found = 0;

    // Look for narrow peaks that stand above their local spectral neighbourhood.
    for (int i = 4; i < bins - 4; ++i) {
        const float centre = db[(size_t)i];
        if (centre < -72.0f || centre < db[(size_t)i - 1] || centre < db[(size_t)i + 1]) continue;
        float neighbour = 0.0f;
        int n = 0;
        for (int d = 2; d <= 8; ++d) {
            neighbour += db[(size_t)(i - d)] + db[(size_t)(i + d)];
            n += 2;
        }
        const float prominence = centre - neighbour / (float)n;
        if (prominence >= sensitivity && found < (int)candidates.size()) {
            const float hz = (float)i * (float)currentSampleRate / (float)fftSize;
            if (hz >= 90.0f && hz <= 10000.0f)
                candidates[(size_t)found++] = { hz, prominence };
        }
    }

    std::sort(candidates.begin(), candidates.begin() + found,
        [](const Candidate& a, const Candidate& b) { return a.prominence > b.prominence; });

    std::array<bool, numCuts> used {};
    int active = 0;
    float totalReduction = 0.0f;
    for (int c = 0; c < juce::jmin(found, maxAllowed); ++c) {
        const auto candidate = candidates[(size_t)c];
        int slot = -1;
        float closest = 1.0e9f;
        for (int s = 0; s < numCuts; ++s) {
            if (used[(size_t)s]) continue;
            const float distance = std::abs(std::log(candidate.hz / cuts[(size_t)s].targetFrequency));
            if (distance < closest) { closest = distance; slot = s; }
        }
        if (slot < 0) break;
        used[(size_t)slot] = true;
        auto& cut = cuts[(size_t)slot];
        cut.targetFrequency = candidate.hz;
        cut.q = sharpness;
        cut.targetGainDb = -juce::jlimit(0.0f, 9.0f, (candidate.prominence - sensitivity + 2.0f) * 0.55f) * (amount / 100.0f);
        if (cut.targetGainDb < -0.35f) { ++active; totalReduction += -cut.targetGainDb; }
    }

    for (int s = 0; s < numCuts; ++s)
        if (!used[(size_t)s]) cuts[(size_t)s].targetGainDb = 0.0f;

    activeCuts.store(active, std::memory_order_relaxed);
    reductionDb.store(active > 0 ? totalReduction / (float)active : 0.0f, std::memory_order_relaxed);
}

void ResonanceKillerAudioProcessor::updateFilters()
{
    for (auto& cut : cuts) {
        cut.frequency += (cut.targetFrequency - cut.frequency) * 0.18f;
        cut.gainDb += (cut.targetGainDb - cut.gainDb) * 0.22f;
        auto coeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, juce::jlimit(40.0f, (float)currentSampleRate * 0.45f, cut.frequency),
            cut.q, juce::Decibels::decibelsToGain(cut.gainDb));
        for (int ch = 0; ch < 2; ++ch) {
            *cut.filters[(size_t)ch].coefficients = *coeff;
        }
    }
}

void ResonanceKillerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = getTotalNumInputChannels();
    const int samples = buffer.getNumSamples();
    const float mix = parameters.getRawParameterValue("mix")->load() * 0.01f;
    if (dryBuffer.getNumSamples() < samples)
        dryBuffer.setSize(2, samples, false, false, true);
    for (int ch = 0; ch < juce::jmin(2, buffer.getNumChannels()); ++ch)
        dryBuffer.copyFrom(ch, 0, buffer, ch, 0, samples);

    for (int i = 0; i < samples; ++i) {
        float mono = 0.0f;
        for (int ch = 0; ch < channels; ++ch) mono += buffer.getReadPointer(ch)[i];
        mono /= (float)juce::jmax(1, channels);
        analysisFifo[(size_t)fifoIndex++] = mono;
        if (fifoIndex >= fftSize) {
            fifoIndex = 0;
            analyseFrame();
        }
    }

    if (++updateCounter >= 3) { updateCounter = 0; updateFilters(); }

    for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch) {
        auto* data = buffer.getWritePointer(ch);
        const auto* dryData = ch < dryBuffer.getNumChannels() ? dryBuffer.getReadPointer(ch) : nullptr;
        for (int i = 0; i < samples; ++i) {
            float wet = data[i];
            for (int s = 0; s < numCuts; ++s)
                wet = cuts[(size_t)s].filters[(size_t)juce::jmin(ch, 1)].processSample(wet);
            data[i] = dryData ? dryData[i] + (wet - dryData[i]) * mix : wet;
        }
    }
    for (int ch = channels; ch < getTotalNumOutputChannels(); ++ch) buffer.clear(ch, 0, samples);
}

void ResonanceKillerAudioProcessor::copySpectrum(float* dest, int count) const
{
    for (int i = 0; i < count; ++i)
        dest[i] = spectrum[(size_t)juce::jlimit(0, 127, i)].load(std::memory_order_relaxed);
}

void ResonanceKillerAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void ResonanceKillerAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ResonanceKillerAudioProcessor();
}
