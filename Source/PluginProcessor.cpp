#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    void storeMax (std::atomic<float>& target, float value) noexcept
    {
        if (value > target.load (std::memory_order_relaxed))
            target.store (value, std::memory_order_relaxed);
    }
}

VoxWaveGlueProcessor::VoxWaveGlueProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoxWaveGlue", createLayout()),
      threshold (*apvts.getRawParameterValue (ParamID::threshold)),
      ratio     (*apvts.getRawParameterValue (ParamID::ratio)),
      attack    (*apvts.getRawParameterValue (ParamID::attack)),
      release   (*apvts.getRawParameterValue (ParamID::release)),
      makeUp    (*apvts.getRawParameterValue (ParamID::makeUp)),
      scHpf     (*apvts.getRawParameterValue (ParamID::scHpf)),
      mix       (*apvts.getRawParameterValue (ParamID::mix)),
      midSide   (*apvts.getRawParameterValue (ParamID::midSide)),
      softClip  (*apvts.getRawParameterValue (ParamID::softClip))
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VoxWaveGlueProcessor::createLayout()
{
    using namespace juce;
    using Attributes = AudioParameterFloatAttributes;

    const auto id = [] (const char* name) { return ParameterID { name, 1 }; };

    const auto decibels = Attributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; });
    const auto hertz = Attributes().withLabel ("Hz").withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v)) + " Hz"; });
    const auto percent = Attributes().withLabel ("%").withStringFromValueFunction (
        [] (float v, int) { return String (v, 1) + " %"; });

    NormalisableRange<float> hpfRange (20.0f, 300.0f);
    hpfRange.setSkewForCentre (90.0f);

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat>  (id (ParamID::threshold), "Threshold", NormalisableRange<float> (-20.0f, 20.0f), 20.0f, decibels),
                std::make_unique<AudioParameterChoice> (id (ParamID::ratio),     "Ratio",     StringArray { "2:1", "4:1", "10:1" }, 1),
                std::make_unique<AudioParameterChoice> (id (ParamID::attack),    "Attack",    StringArray { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 4),
                std::make_unique<AudioParameterChoice> (id (ParamID::release),   "Release",   StringArray { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" }, GlueCompressor::autoRelease),
                std::make_unique<AudioParameterFloat>  (id (ParamID::makeUp),    "Make-Up",   NormalisableRange<float> (0.0f, 20.0f), 0.0f, decibels),
                std::make_unique<AudioParameterFloat>  (id (ParamID::scHpf),     "Sidechain HPF", hpfRange, 20.0f, hertz),
                std::make_unique<AudioParameterFloat>  (id (ParamID::mix),       "Mix",       NormalisableRange<float> (0.0f, 100.0f), 100.0f, percent),
                std::make_unique<AudioParameterChoice> (id (ParamID::midSide),   "Mode",      StringArray { "Stereo", "M/S" }, 0),
                std::make_unique<AudioParameterBool>   (id (ParamID::softClip),  "Soft Clip", false));

    return layout;
}

GlueCompressor::Parameters VoxWaveGlueProcessor::readParameters() const noexcept
{
    GlueCompressor::Parameters p;
    p.thresholdDb = threshold.load();
    p.ratio       = juce::roundToInt (ratio.load());
    p.attack      = juce::roundToInt (attack.load());
    p.release     = juce::roundToInt (release.load());
    p.makeUpDb    = makeUp.load();
    p.sidechainHz = scHpf.load();
    p.mix         = mix.load() * 0.01f;
    p.midSide     = midSide.load() > 0.5f;
    p.softClip    = softClip.load() > 0.5f;
    return p;
}

void VoxWaveGlueProcessor::prepareToPlay (double sampleRate, int)
{
    compressor.prepare (sampleRate);
}

void VoxWaveGlueProcessor::reset()
{
    compressor.reset();
}

bool VoxWaveGlueProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == layouts.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

void VoxWaveGlueProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto stereo = getMainBusNumOutputChannels() > 1 && buffer.getNumChannels() > 1;

    if (numSamples == 0 || buffer.getNumChannels() == 0)
        return;

    compressor.setParameters (readParameters());
    compressor.process (buffer.getWritePointer (0), stereo ? buffer.getWritePointer (1) : nullptr, numSamples);

    storeMax (gainReduction, compressor.getBlockGainReduction());

    const auto peakL = buffer.getMagnitude (0, 0, numSamples);
    storeMax (outputPeak[0], peakL);
    storeMax (outputPeak[1], stereo ? buffer.getMagnitude (1, 0, numSamples) : peakL);
}

juce::AudioProcessorEditor* VoxWaveGlueProcessor::createEditor()
{
    return new VoxWaveGlueEditor (*this);
}

void VoxWaveGlueProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void VoxWaveGlueProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.stateRestored();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxWaveGlueProcessor();
}
