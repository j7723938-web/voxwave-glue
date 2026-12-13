#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
    inline const juce::Colour accent     { 0xffff2d55 };
    inline const juce::Colour background { 0xff0d0d12 };
    inline const juce::Colour text       { 0xfff5f5f7 };
    inline const juce::Colour textDim    { 0xff9a9aa6 };

    /** Inter Medium / SemiBold, embedded in the binary. */
    juce::Font font (float height, bool semiBold = false);

    /** A frosted glass surface: light fill, top sheen and a hairline edge. */
    void drawGlassPanel (juce::Graphics&, juce::Rectangle<float> bounds, float cornerSize);
}

class VoxWaveLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VoxWaveLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

private:
    struct Typefaces;
    friend juce::Font theme::font (float, bool);

    juce::SharedResourcePointer<Typefaces> typefaces; // keeps the fonts loaded

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveLookAndFeel)
};
