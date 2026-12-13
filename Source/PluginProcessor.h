#pragma once

#include "DSP/GlueCompressor.h"
#include "PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace ParamID
{
    inline constexpr auto threshold = "threshold";
    inline constexpr auto ratio     = "ratio";
    inline constexpr auto attack    = "attack";
    inline constexpr auto release   = "release";
    inline constexpr auto makeUp    = "makeup";
    inline constexpr auto scHpf     = "schpf";
    inline constexpr auto mix       = "mix";
    inline constexpr auto midSide   = "midside";
    inline constexpr auto softClip  = "softclip";
}

class VoxWaveGlueProcessor final : public juce::AudioProcessor
{
public:
    VoxWaveGlueProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Maximum since the last call; meant for the editor's meter timer. */
    float readGainReductionDb() noexcept { return gainReduction.exchange (0.0f, std::memory_order_relaxed); }
    float readOutputPeak (int channel) noexcept { return outputPeak[(size_t) channel].exchange (0.0f, std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    GlueCompressor::Parameters readParameters() const noexcept;

    GlueCompressor compressor;

    std::atomic<float>& threshold;
    std::atomic<float>& ratio;
    std::atomic<float>& attack;
    std::atomic<float>& release;
    std::atomic<float>& makeUp;
    std::atomic<float>& scHpf;
    std::atomic<float>& mix;
    std::atomic<float>& midSide;
    std::atomic<float>& softClip;

    std::atomic<float> gainReduction { 0.0f };
    std::array<std::atomic<float>, 2> outputPeak {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveGlueProcessor)
};
