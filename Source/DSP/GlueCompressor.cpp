#include "GlueCompressor.h"

#include <cmath>

namespace
{
    constexpr std::array<double, GlueCompressor::numAttacks>      attackSeconds  { 0.0001, 0.0003, 0.001, 0.003, 0.01, 0.03 };
    constexpr std::array<double, GlueCompressor::numReleases - 1> releaseSeconds { 0.1, 0.3, 0.6, 1.2 };

    struct RatioSetting { float ratio, kneeDb; };
    constexpr std::array<RatioSetting, GlueCompressor::numRatios> ratios {{ { 2.0f, 6.0f }, { 4.0f, 4.0f }, { 10.0f, 2.0f } }};

    // Detector hold between waveform peaks. Keeps the static curve accurate and
    // low frequencies clean without noticeably lengthening the release.
    constexpr double peakDecaySeconds = 0.01;

    // Auto release: a short transient recovers with the fast constant, sustained
    // gain reduction charges the slow stage, which then lets go gradually.
    constexpr double autoFastSeconds = 0.1, autoChargeSeconds = 0.4, autoSlowSeconds = 2.5;
    constexpr float  autoSlowShare = 0.6f;

    constexpr float dbToNeper = 0.115129255f; // ln (10) / 20
    constexpr float neperToDb = 8.68588964f;

    // VCA colour: 2nd and 3rd harmonic amounts, growing with gain reduction
    constexpr float evenAmount = 0.004f, oddAmount = 0.008f, colourPerDb = 0.25f;
}

float GlueCompressor::coefficientFor (double seconds) const noexcept
{
    return (float) std::exp (-1.0 / (seconds * sampleRate));
}

void GlueCompressor::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    filter.prepare (sampleRate);

    peakDecay       = coefficientFor (peakDecaySeconds);
    autoFastCoeff   = coefficientFor (autoFastSeconds);
    autoChargeCoeff = coefficientFor (autoChargeSeconds);
    autoSlowCoeff   = coefficientFor (autoSlowSeconds);
    dcCoeff         = (float) std::exp (-juce::MathConstants<double>::twoPi * 8.0 / sampleRate);

    for (auto* s : { &threshold, &makeUp, &mix, &midSide, &clip, &cutoff })
        s->reset (sampleRate, 0.02);

    reset();
}

void GlueCompressor::reset()
{
    filter.reset();
    detectors = {};
    dcBlockers = {};
    blockGainReduction = 0.0f;
    firstUpdate = true; // the next setParameters() jumps instead of ramping
}

void GlueCompressor::setParameters (const Parameters& p) noexcept
{
    params = p;

    const auto& r = ratios[(size_t) juce::jlimit (0, numRatios - 1, p.ratio)];
    slope = 1.0f - 1.0f / r.ratio;
    knee = r.kneeDb;

    attackCoeff = coefficientFor (attackSeconds[(size_t) juce::jlimit (0, numAttacks - 1, p.attack)]);

    if (p.release < autoRelease)
        releaseCoeff = coefficientFor (releaseSeconds[(size_t) juce::jmax (0, p.release)]);

    threshold.setTargetValue (p.thresholdDb);
    makeUp   .setTargetValue (p.makeUpDb);
    mix      .setTargetValue (p.mix);
    midSide  .setTargetValue (p.midSide ? 1.0f : 0.0f);
    clip     .setTargetValue (p.softClip ? 1.0f : 0.0f);
    cutoff   .setTargetValue (p.sidechainHz);

    if (firstUpdate)
    {
        for (auto* s : { &threshold, &makeUp, &mix, &midSide, &clip, &cutoff })
            s->setCurrentAndTargetValue (s->getTargetValue());

        firstUpdate = false;
    }
}

float GlueCompressor::computeTarget (Detector& d, float rectified, float thresholdDb) const noexcept
{
    d.peak = juce::jmax (rectified, d.peak * peakDecay);

    if (d.peak < 1.0e-5f)
        return 0.0f;

    const auto over = neperToDb * std::log (d.peak) - referenceDbFS - thresholdDb;

    if (over <= -0.5f * knee)
        return 0.0f;

    if (over >= 0.5f * knee)
        return slope * over;

    const auto x = over + 0.5f * knee;
    return slope * x * x / (2.0f * knee);
}

void GlueCompressor::advance (Detector& d, float target) const noexcept
{
    auto floorDb = target;
    auto release = releaseCoeff;

    if (params.release == autoRelease)
    {
        const auto slowTarget = autoSlowShare * target;
        const auto c = slowTarget > d.slow ? autoChargeCoeff : autoSlowCoeff;
        d.slow = slowTarget + (d.slow - slowTarget) * c;

        floorDb = juce::jmax (target, d.slow);
        release = autoFastCoeff;
    }
    else
    {
        d.slow = 0.0f;
    }

    if (target > d.gr)
        d.gr = target + (d.gr - target) * attackCoeff;
    else if (floorDb < d.gr)
        d.gr = floorDb + (d.gr - floorDb) * release;
}

float GlueCompressor::colour (int channel, float x, float amount) noexcept
{
    // Bounded, so hot signals never blow up the polynomial. Only the added
    // harmonics are DC-blocked; the fundamental keeps its phase.
    const auto u = x / std::sqrt (1.0f + x * x);
    const auto harmonics = amount * u * u * (evenAmount - oddAmount * u);

    auto& dc = dcBlockers[(size_t) channel];
    dc.y1 = harmonics - dc.x1 + dcCoeff * dc.y1;
    dc.x1 = harmonics;
    return x + dc.y1;
}

void GlueCompressor::process (float* left, float* right, int numSamples) noexcept
{
    const bool stereo = right != nullptr;
    auto maxGr = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // The filter coefficients need a tan(), so ramp them at a reduced rate.
        if ((i & 15) == 0)
            filter.setCutoff (cutoff.skip (juce::jmin (16, numSamples - i)));

        const auto thr    = threshold.getNextValue();
        const auto gainDb = makeUp.getNextValue();
        const auto wetMix = mix.getNextValue();
        const auto ms     = midSide.getNextValue();
        const auto clipMix = clip.getNextValue();

        const auto inL = left[i];
        const auto inR = stereo ? right[i] : inL;

        const auto scL = filter.process (0, inL);
        const auto scR = stereo ? filter.process (1, inR) : scL;

        float wetL, wetR, grL;

        if (! stereo || (ms <= 0.0f && ! params.midSide))
        {
            // 100 % linked: both channels share one detector and one gain.
            auto& d = detectors[0];
            advance (d, computeTarget (d, juce::jmax (std::abs (scL), std::abs (scR)), thr));
            detectors[1] = d; // so that switching to M/S starts from the same gain

            const auto gain = std::exp ((gainDb - d.gr) * dbToNeper);
            wetL = inL * gain;
            wetR = inR * gain;
            grL = d.gr;
        }
        else
        {
            const auto linked = juce::jmax (std::abs (scL), std::abs (scR));
            const auto mid  = params.midSide ? std::abs (0.5f * (scL + scR)) : linked;
            const auto side = params.midSide ? std::abs (0.5f * (scL - scR)) : linked;

            advance (detectors[0], computeTarget (detectors[0], mid,  thr));
            advance (detectors[1], computeTarget (detectors[1], side, thr));

            // `ms` cross-fades the side gain when the mode is toggled.
            const auto grM = detectors[0].gr;
            const auto grS = grM + ms * (detectors[1].gr - grM);

            const auto m = 0.5f * (inL + inR) * std::exp ((gainDb - grM) * dbToNeper);
            const auto s = 0.5f * (inL - inR) * std::exp ((gainDb - grS) * dbToNeper);
            wetL = m + s;
            wetR = m - s;
            grL = juce::jmax (grM, grS);
        }

        maxGr = juce::jmax (maxGr, grL);

        const auto amount = 1.0f + colourPerDb * juce::jmin (grL, 12.0f);

        auto finish = [&] (int channel, float dry, float wet)
        {
            const auto mixed = dry + wetMix * (colour (channel, wet, amount) - dry);
            return clipMix > 0.0f ? mixed + clipMix * (SoftClipper::process (mixed) - mixed) : mixed;
        };

        left[i] = finish (0, inL, wetL);

        if (stereo)
            right[i] = finish (1, inR, wetR);
    }

    // One NaN from an upstream plugin must not silence us for good.
    if (! std::isfinite (detectors[0].gr + detectors[1].gr + detectors[0].peak + detectors[1].peak
                         + filter.getStateSum() + dcBlockers[0].y1 + dcBlockers[1].y1))
    {
        reset();
        maxGr = 0.0f;
    }

    blockGainReduction = maxGr;
}
