#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "LookAndFeel.h"

/** Rotary knob attached to a parameter, with the title above and the value drawn
    inside the knob (see VoxWaveLookAndFeel::drawRotarySlider). The drawn position
    glides smoothly towards the parameter value. */
class GlassKnob final : public juce::Component, private juce::Timer
{
public:
    /** If `litValue` is given, the knob fills with the accent colour while it holds that value. */
    GlassKnob (const juce::String& title, juce::AudioProcessorValueTreeState&,
               const juce::String& parameterID, std::optional<double> litValue = {});

    /** Places the title at the top of `slot` and a square knob of the given size
        right below it. Component bounds may overlap with the next knob's title,
        because a knob's lowest pixels are always empty. */
    void place (juce::Point<int> topCentre, int knobSize);

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;

    /** Knob body in the parent's coordinate space, for the shadow layer. */
    VoxWaveLookAndFeel::KnobGeometry getGeometryInParent() const;

    static constexpr int titleHeight = 14;

private:
    void timerCallback() override;
    void valueChanged();

    const juce::String titleText;
    const std::optional<double> litValue;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    double displayPosition = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassKnob)
};
