#include "GlassKnob.h"
#include "LookAndFeel.h"

GlassKnob::Dial::Dial()
    : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow)
{
    setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (200);
}

void GlassKnob::Dial::setLit (bool shouldBeLit)
{
    if (std::exchange (lit, shouldBeLit) != shouldBeLit)
        repaint();
}

// The timer only runs while the hover glow is fading.
void GlassKnob::Dial::mouseEnter (const juce::MouseEvent& e) { juce::Slider::mouseEnter (e); startTimerHz (60); }
void GlassKnob::Dial::mouseExit  (const juce::MouseEvent& e) { juce::Slider::mouseExit (e);  startTimerHz (60); }
void GlassKnob::Dial::mouseUp    (const juce::MouseEvent& e) { juce::Slider::mouseUp (e);    startTimerHz (60); }

void GlassKnob::Dial::timerCallback()
{
    const auto target = isMouseOverOrDragging (true) ? 1.0f : 0.0f;
    glow += (target - glow) * 0.25f;

    if (std::abs (target - glow) < 0.02f)
    {
        glow = target;
        stopTimer();
    }

    repaint();
}

GlassKnob::GlassKnob (juce::AudioProcessorValueTreeState& state, const juce::String& parameterID,
                      const juce::String& titleText, std::optional<double> litValue)
    : attachment (state, parameterID, dial)
{
    title.setText (titleText, juce::dontSendNotification);
    title.setFont (theme::font (11.0f, true));
    title.setColour (juce::Label::textColourId, theme::textDim);
    title.setJustificationType (juce::Justification::centred);
    title.setInterceptsMouseClicks (false, false);

    dial.setTitle (titleText);

    if (litValue.has_value())
    {
        dial.onValueChange = [this, litValue] { dial.setLit (juce::approximatelyEqual (dial.getValue(), *litValue)); };
        dial.onValueChange();
    }

    addAndMakeVisible (title);
    addAndMakeVisible (dial);
}

void GlassKnob::resized()
{
    auto area = getLocalBounds();
    title.setBounds (area.removeFromTop (16));
    dial.setBounds (area);
}
