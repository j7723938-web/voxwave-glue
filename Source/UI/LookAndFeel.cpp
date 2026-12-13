#include "LookAndFeel.h"
#include "GlassKnob.h"

#include <BinaryData.h>

struct VoxWaveLookAndFeel::Typefaces
{
    juce::Typeface::Ptr medium   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf,   BinaryData::InterMedium_ttfSize);
    juce::Typeface::Ptr semiBold = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
};

juce::Font theme::font (float height, bool semiBold)
{
    juce::SharedResourcePointer<VoxWaveLookAndFeel::Typefaces> faces;
    return juce::Font (juce::FontOptions (semiBold ? faces->semiBold : faces->medium).withHeight (height));
}

void theme::drawGlassPanel (juce::Graphics& g, juce::Rectangle<float> bounds, float cornerSize)
{
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.095f), bounds.getY(),
                                                       juce::Colours::white.withAlpha (0.035f), bounds.getBottom()));
    g.fillRoundedRectangle (bounds, cornerSize);

    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.28f), bounds.getY(),
                                                       juce::Colours::white.withAlpha (0.05f), bounds.getBottom()));
    g.drawRoundedRectangle (bounds.reduced (0.5f), cornerSize, 1.0f);
}

VoxWaveLookAndFeel::VoxWaveLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, theme::accent.withAlpha (0.5f));
    setColour (juce::Label::textColourId, theme::text);
    setColour (juce::Label::outlineWhenEditingColourId, theme::accent.withAlpha (0.6f));
    setColour (juce::TextEditor::focusedOutlineColourId, theme::accent.withAlpha (0.6f));
    setColour (juce::CaretComponent::caretColourId, theme::accent);
}

void VoxWaveLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto* dial = dynamic_cast<GlassKnob::Dial*> (&slider);
    const auto glow = dial != nullptr ? dial->getGlow() : 0.0f;
    const auto lit  = dial != nullptr && dial->isLit();

    const auto area   = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto centre = area.getCentre();
    const auto arcRadius  = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
    const auto bodyRadius = arcRadius - 7.0f;
    const auto angle = startAngle + position * (endAngle - startAngle);
    const auto body  = juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre);

    const auto strokeArc = [&] (float from, float to, float thickness, juce::Colour colour)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (arc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    strokeArc (startAngle, endAngle, 3.0f, juce::Colours::white.withAlpha (0.10f));

    if (angle > startAngle + 0.01f)
    {
        // Layered translucent strokes read as a glow at a fraction of a blur's cost.
        strokeArc (startAngle, angle, 11.0f, theme::accent.withAlpha (0.07f + 0.07f * glow));
        strokeArc (startAngle, angle, 7.0f,  theme::accent.withAlpha (0.14f + 0.12f * glow));
        strokeArc (startAngle, angle, 3.0f,  theme::accent.brighter (0.15f * glow));
    }

    if (lit)
    {
        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.brighter (0.15f), body.getY(),
                                                           theme::accent.darker (0.45f), body.getBottom()));
    }
    else
    {
        const auto lift = 0.05f * glow;
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.17f + lift), body.getY(),
                                                           juce::Colours::white.withAlpha (0.05f + lift), body.getBottom()));
    }

    g.fillEllipse (body);

    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.40f + 0.2f * glow), body.getY(),
                                                       juce::Colours::white.withAlpha (0.06f), body.getBottom()));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    g.setColour (theme::text);
    g.drawLine ({ centre.getPointOnCircumference (bodyRadius * 0.48f, angle),
                  centre.getPointOnCircumference (bodyRadius * 0.82f, angle) }, 2.5f);
}

juce::Label* VoxWaveLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (theme::font (13.0f));
    label->setJustificationType (juce::Justification::centred);
    return label;
}

void VoxWaveLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (3.0f);
    const auto corner = juce::jmin (9.0f, bounds.getHeight() * 0.5f);

    if (button.getToggleState())
    {
        const auto halo = highlighted ? 0.22f : 0.14f;
        g.setColour (theme::accent.withAlpha (halo));
        g.fillRoundedRectangle (bounds.expanded (3.0f), corner + 3.0f);
        g.fillRoundedRectangle (bounds.expanded (1.5f), corner + 1.5f);

        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.brighter (0.12f), bounds.getY(),
                                                           theme::accent.darker (0.2f), bounds.getBottom()));
        g.fillRoundedRectangle (bounds, corner);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.18f : highlighted ? 0.13f : 0.07f));
        g.fillRoundedRectangle (bounds, corner);
    }

    g.setColour (juce::Colours::white.withAlpha (button.getToggleState() ? 0.30f : 0.14f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.0f);
}

void VoxWaveLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont (theme::font (12.0f, true));
    g.setColour (button.getToggleState() ? juce::Colours::white : theme::textDim);
    g.drawText (button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
}
