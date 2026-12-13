#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

/** Gain reduction, growing downwards from 0 dB. The scale is stretched towards
    the top, where the 2-4 dB of typical bus compression happen. */
class GRMeter final : public juce::Component
{
public:
    /** Call at the UI refresh rate with the maximum since the last call. */
    void push (float gainReductionDb);
    void paint (juce::Graphics&) override;

private:
    float shown = 0.0f;
};

/** Stereo peak meter for the output. */
class OutputMeter final : public juce::Component
{
public:
    void push (float peakLeft, float peakRight);
    void paint (juce::Graphics&) override;

private:
    std::array<float, 2> shown { -100.0f, -100.0f };
};
