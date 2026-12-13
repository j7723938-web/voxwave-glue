#pragma once

#include "PluginProcessor.h"
#include "UI/GRMeter.h"
#include "UI/GlassKnob.h"
#include "UI/LookAndFeel.h"

/** One illuminated button per choice of a parameter. */
class ChoiceButtons final : public juce::Component
{
public:
    explicit ChoiceButtons (juce::AudioParameterChoice&);
    void resized() override;

private:
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
};

class VoxWaveGlueEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoxWaveGlueEditor (VoxWaveGlueProcessor&);
    ~VoxWaveGlueEditor() override;

    void resized() override;

private:
    /** Static glass backdrop, rendered once and cached as an image. */
    struct Backdrop final : public juce::Component
    {
        Backdrop();
        void paint (juce::Graphics&) override;
    };

    void timerCallback() override;

    VoxWaveGlueProcessor& processorRef;
    VoxWaveLookAndFeel lookAndFeel;

    Backdrop backdrop;

    GlassKnob threshold, sidechainHpf;
    juce::Label ratioTitle;
    ChoiceButtons ratio;
    GlassKnob attack, release;
    GlassKnob makeUp, mix;
    GRMeter grMeter;
    OutputMeter outputMeter;

    ChoiceButtons mode;
    juce::TextButton softClip { "SOFT CLIP" };
    juce::AudioProcessorValueTreeState::ButtonAttachment softClipAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveGlueEditor)
};
