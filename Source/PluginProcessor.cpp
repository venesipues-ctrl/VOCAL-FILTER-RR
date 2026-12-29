#include "PluginProcessor.h"
#include "PluginEditor.h"

VocalFilterProcessor::VocalFilterProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VocalFilterRR", createLayout())
{
    inputParam  = apvts.getRawParameterValue (ids::inputGain);
    outputParam = apvts.getRawParameterValue (ids::outputGain);
    bypassParam = apvts.getRawParameterValue (ids::bypass);
}

juce::AudioProcessorValueTreeState::ParameterLayout VocalFilterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto attributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });

    const juce::NormalisableRange<float> range (-24.0f, 24.0f, 0.1f);

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ids::inputGain, 1 }, "Input Gain", range, 0.0f, attributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ids::outputGain, 1 }, "Output Gain", range, 0.0f, attributes));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ids::bypass, 1 }, "Bypass", false));

    return layout;
}

juce::AudioProcessorParameter* VocalFilterProcessor::getBypassParameter() const
{
    return apvts.getParameter (ids::bypass);
}

float VocalFilterProcessor::targetGain() const
{
    if (bypassParam->load() > 0.5f)
        return 1.0f;

    return juce::Decibels::decibelsToGain (inputParam->load() + outputParam->load());
}

void VocalFilterProcessor::prepareToPlay (double sampleRate, int)
{
    gain.reset (sampleRate, 0.02);
    gain.setCurrentAndTargetValue (targetGain());
}

bool VocalFilterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return out == layouts.getMainInputChannelSet();
}

static void storePeak (std::atomic<float>& target, float value)
{
    auto current = target.load();
    while (value > current && ! target.compare_exchange_weak (current, value)) {}
}

void VocalFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    float in = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        in = juce::jmax (in, buffer.getMagnitude (ch, 0, numSamples));
    storePeak (inputPeak, in);

    gain.setTargetValue (targetGain());

    // Unity gain: the signal is left completely untouched
    if (gain.isSmoothing() || gain.getTargetValue() != 1.0f)
    {
        auto* const* data = buffer.getArrayOfWritePointers();
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = gain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                data[ch][i] *= g;
        }
    }

    float out = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        out = juce::jmax (out, buffer.getMagnitude (ch, 0, numSamples));
    storePeak (outputPeak, out);
}

void VocalFilterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("uiWidth", uiWidth.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    uiWidth = juce::jlimit (720, 1600, (int) state.getProperty ("uiWidth", 840));
    uiSizeRestored = true;
    apvts.replaceState (state);
}

juce::AudioProcessorEditor* VocalFilterProcessor::createEditor()
{
    return new VocalFilterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalFilterProcessor();
}
