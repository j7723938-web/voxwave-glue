#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** Titled rotary control, bound to one parameter for its whole lifetime.
    The value below the dial can be clicked and typed into.
*/
class GlassKnob final : public juce::Component
{
public:
    class Dial final : public juce::Slider, private juce::Timer
    {
    public:
        Dial();

        float getGlow() const noexcept { return glow; }
        bool  isLit() const noexcept   { return lit; }
        void  setLit (bool shouldBeLit);

        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit  (const juce::MouseEvent&) override;
        void mouseUp    (const juce::MouseEvent&) override;

    private:
        void timerCallback() override;

        float glow = 0.0f;
        bool  lit = false;
    };

    /** If `litValue` is given, the knob body lights up while it holds that value. */
    GlassKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterID,
               const juce::String& title, std::optional<double> litValue = {});

    void resized() override;

private:
    juce::Label title;
    Dial dial;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassKnob)
};
