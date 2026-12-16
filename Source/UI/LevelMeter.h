#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <array>
#include <voxwave_liquid_glass/voxwave_liquid_glass.h>

/** Output level meter (L/R): thin bars, green -> yellow (from -12 dB) -> red (from -3 dB). */
class LevelMeter : public juce::Component, private juce::Timer
{
public:
    /** source(channel) must return the linear peak since the last call. */
    LevelMeter (std::function<float (int)> peakSource, std::function<int()> channelCountSource)
        : getPeak (std::move (peakSource)), getChannelCount (std::move (channelCountSource))
    {
        startTimerHz (30);
    }

    ~LevelMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto& t = VoxWaveLookAndFeel::theme (*this);
        auto r = getLocalBounds().toFloat();

        g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
        g.setColour (t.textSecondary);
        g.drawText ("OUT", r.removeFromLeft (36.0f), Justification::centredLeft);

        const float maxPeak = jmax (peakHoldDb[0], channels > 1 ? peakHoldDb[1] : minDb);
        g.setFont (VoxWaveLookAndFeel::font (11.0f));
        g.setColour (maxPeak >= 0.0f ? t.meterRed : t.textPrimary);
        g.drawText (maxPeak <= minDb + 0.1f ? "-inf" : String (maxPeak, 1) + " dB",
                    r.removeFromRight (62.0f), Justification::centredRight);

        auto bars = r.reduced (6.0f, 0.0f);
        const float barHeight = 4.0f, gap = 4.0f;
        const float totalHeight = (float) channels * barHeight + (float) (channels - 1) * gap;
        float y = bars.getCentreY() - totalHeight * 0.5f;

        for (int ch = 0; ch < channels; ++ch, y += barHeight + gap)
        {
            const Rectangle<float> bar (bars.getX(), y, bars.getWidth(), barHeight);
            g.setColour (t.meterBackground);
            g.fillRoundedRectangle (bar, 2.0f);

            const float level = levelDb[(size_t) ch];
            if (level > minDb)
            {
                const auto filled = bar.withWidth (bar.getWidth() * dbToProportion (level));
                ColourGradient grad (t.meterGreen, bar.getX(), 0.0f, t.meterRed, bar.getRight(), 0.0f, false);
                grad.addColour (dbToProportion (-12.0f), t.meterGreen);
                grad.addColour (dbToProportion (-6.0f),  t.meterYellow);
                grad.addColour (dbToProportion (-3.0f),  t.meterYellow);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (filled, 2.0f);
            }

            // Peak-hold tick
            const float hold = peakHoldDbPerChannel[(size_t) ch];
            if (hold > minDb)
            {
                const float hx = bar.getX() + bar.getWidth() * dbToProportion (hold);
                g.setColour (hold >= -3.0f ? t.meterRed : t.textPrimary);
                g.fillRect (Rectangle<float> (hx - 1.0f, bar.getY(), 2.0f, barHeight));
            }
        }
    }

private:
    static float dbToProportion (float db) noexcept { return juce::jlimit (0.0f, 1.0f, (db - minDb) / (0.0f - minDb)); }

    void timerCallback() override
    {
        channels = juce::jlimit (1, 2, getChannelCount());
        bool changed = false;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float db = juce::Decibels::gainToDecibels (getPeak (ch), minDb);
            auto& level = levelDb[(size_t) ch];
            const float next = db > level ? db : juce::jmax (minDb, level - 1.2f);   // ~36 dB/s fall-off
            changed |= std::abs (next - level) > 0.05f;
            level = next;

            auto& hold = peakHoldDbPerChannel[(size_t) ch];
            auto& age  = holdAge[(size_t) ch];
            if (db >= hold) { hold = db; age = 0; }
            else if (++age > 45) { hold = juce::jmax (minDb, hold - 1.5f); changed = true; }
        }

        peakHoldDb[0] = peakHoldDbPerChannel[0];
        peakHoldDb[1] = peakHoldDbPerChannel[1];

        if (changed)
            repaint();
    }

    static constexpr float minDb = -48.0f;
    std::function<float (int)> getPeak;
    std::function<int()> getChannelCount;
    int channels = 2;
    std::array<float, 2> levelDb { minDb, minDb }, peakHoldDb { minDb, minDb }, peakHoldDbPerChannel { minDb, minDb };
    std::array<int, 2> holdAge { 0, 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeter)
};
