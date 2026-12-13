#include "GRMeter.h"
#include "LookAndFeel.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace
{
    constexpr int headerHeight = 16, footerHeight = 18, scaleWidth = 22;
    constexpr float maxGr = 20.0f, minOutput = -48.0f, maxOutput = 3.0f;

    float grToProportion (float db)     { return std::pow (juce::jlimit (0.0f, 1.0f, db / maxGr), 0.6f); }
    float outputToProportion (float db) { return juce::jlimit (0.0f, 1.0f, (db - minOutput) / (maxOutput - minOutput)); }

    struct Layout
    {
        explicit Layout (juce::Rectangle<int> bounds)
            : header (bounds.removeFromTop (headerHeight)),
              footer (bounds.removeFromBottom (footerHeight)),
              scale (bounds.reduced (0, 6).removeFromRight (scaleWidth).toFloat()),
              bar (bounds.reduced (0, 6).withTrimmedRight (scaleWidth).toFloat())
        {
        }

        juce::Rectangle<int> header, footer;
        juce::Rectangle<float> scale, bar;
    };

    void drawTexts (juce::Graphics& g, const Layout& layout, const juce::String& title, const juce::String& value)
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText (title, layout.header, juce::Justification::centred, false);

        g.setColour (theme::text);
        g.setFont (theme::font (13.0f));
        g.drawText (value, layout.footer, juce::Justification::centred, false);
    }

    void drawTick (juce::Graphics& g, const Layout& layout, float y, int value)
    {
        g.setColour (theme::textDim.withAlpha (0.8f));
        g.setFont (theme::font (9.5f));
        g.drawText (juce::String (value), layout.scale.withY (y - 6.0f).withHeight (12.0f), juce::Justification::centred, false);
    }

    void drawTrack (juce::Graphics& g, juce::Rectangle<float> track)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (track, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (track.reduced (0.5f), 4.0f, 1.0f);
    }
}

void GRMeter::push (float gainReductionDb)
{
    // Ballistics come from the compressor itself; this only hides refresh jitter.
    auto next = gainReductionDb > shown ? gainReductionDb : shown + (gainReductionDb - shown) * 0.5f;

    if (next < 0.02f)
        next = 0.0f;

    if (std::abs (next - shown) > 0.005f || (next == 0.0f && shown != 0.0f))
    {
        shown = next;
        repaint();
    }
}

void GRMeter::paint (juce::Graphics& g)
{
    const Layout layout (getLocalBounds());
    drawTexts (g, layout, "GR", juce::String (shown, 1));

    const auto track = layout.bar.withSizeKeepingCentre (16.0f, layout.bar.getHeight());
    drawTrack (g, track);

    const auto fill = track.withHeight (track.getHeight() * grToProportion (shown));

    if (fill.getHeight() > 0.5f)
    {
        g.setColour (theme::accent.withAlpha (0.10f));
        g.fillRoundedRectangle (fill.expanded (4.0f), 8.0f);
        g.setColour (theme::accent.withAlpha (0.18f));
        g.fillRoundedRectangle (fill.expanded (2.0f), 6.0f);
        g.setColour (theme::accent);
        g.fillRoundedRectangle (fill, juce::jmin (4.0f, fill.getHeight() * 0.5f));
    }

    for (const auto db : { 0, 2, 4, 8, 12, 20 })
        drawTick (g, layout, track.getY() + track.getHeight() * grToProportion ((float) db), db);
}

void OutputMeter::push (float peakLeft, float peakRight)
{
    const std::array<float, 2> peaks { peakLeft, peakRight };
    auto changed = false;

    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const auto db = juce::Decibels::gainToDecibels (peaks[i], -100.0f);
        const auto next = juce::jmax (db, shown[i] - 1.0f, -100.0f); // 30 dB/s fall at 30 Hz
        changed = changed || ! juce::approximatelyEqual (next, shown[i]);
        shown[i] = next;
    }

    if (changed)
        repaint();
}

void OutputMeter::paint (juce::Graphics& g)
{
    const Layout layout (getLocalBounds());
    const auto peak = juce::jmax (shown[0], shown[1]);
    drawTexts (g, layout, "OUT", peak <= -60.0f ? juce::String ("-inf") : juce::String (peak, 1));

    auto bars = layout.bar.withSizeKeepingCentre (20.0f, layout.bar.getHeight());

    for (const auto db : shown)
    {
        const auto track = bars.removeFromLeft (9.0f);
        bars.removeFromLeft (2.0f);
        drawTrack (g, track);

        const auto fill = track.withTop (track.getBottom() - track.getHeight() * outputToProportion (db));

        if (fill.getHeight() > 0.5f)
        {
            g.setColour (db > 0.0f ? theme::accent : theme::text.withAlpha (0.85f));
            g.fillRoundedRectangle (fill, juce::jmin (4.0f, fill.getHeight() * 0.5f));
        }
    }

    for (const auto db : { 0, -6, -12, -24, -48 })
        drawTick (g, layout, layout.bar.getBottom() - layout.bar.getHeight() * outputToProportion ((float) db), db);
}
