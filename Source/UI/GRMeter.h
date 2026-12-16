#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <voxwave_liquid_glass/voxwave_liquid_glass.h>

/** Gain-reduction meter (0 .. 12 dB):
    a thin (4 px) pink bar with a soft glow. */
class GRMeter : public juce::Component, private juce::Timer
{
public:
    /** The source must return the maximum gain reduction in dB since the last call. */
    explicit GRMeter (std::function<float()> gainReductionSource)
        : getGainReduction (std::move (gainReductionSource))
    {
        startTimerHz (30);
    }

    ~GRMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto& t = VoxWaveLookAndFeel::theme (*this);
        auto r = getLocalBounds().toFloat();

        g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
        g.setColour (t.textSecondary);
        g.drawText ("GR", r.removeFromLeft (30.0f), Justification::centredLeft);

        g.setFont (VoxWaveLookAndFeel::font (11.0f));
        g.setColour (t.textPrimary);
        g.drawText (displayed > 0.05f ? "-" + String (displayed, 1) + " dB" : "0.0 dB",
                    r.removeFromRight (62.0f), Justification::centredRight);

        auto bar = r.reduced (6.0f, 0.0f).withSizeKeepingCentre (r.getWidth() - 12.0f, 4.0f);
        g.setColour (t.meterBackground);
        g.fillRoundedRectangle (bar, 2.0f);

        if (displayed > 0.01f)
        {
            const float proportion = jlimit (0.0f, 1.0f, displayed / maxDb);
            const auto filled = bar.withWidth (jmax (4.0f, bar.getWidth() * proportion));

            Path p;
            p.addRoundedRectangle (filled, 2.0f);
            DropShadow (t.accent.withAlpha (0.3f), 6, {}).drawForPath (g, p);   // 0 0 6px glow
            g.setColour (t.accent);
            g.fillPath (p);
        }
    }

private:
    void timerCallback() override
    {
        const float target = getGainReduction();
        float next = target > displayed ? target : displayed + 0.25f * (target - displayed);
        if (next < 0.005f)
            next = 0.0f;

        if (! juce::exactlyEqual (next, displayed))
        {
            displayed = next;
            repaint();
        }
    }

    static constexpr float maxDb = 12.0f;
    std::function<float()> getGainReduction;
    float displayed = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GRMeter)
};
