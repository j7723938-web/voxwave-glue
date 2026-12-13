#pragma once

#include "SidechainFilter.h"
#include "SoftClipper.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>

/** G-series style VCA bus compressor.

    Signal flow:
      detector: input -> HPF -> (L/R or M/S) -> peak rectifier -> dB -> gain computer -> timing
      audio:    input -> VCA gain (incl. make-up) -> VCA colour -> dry/wet -> soft clip

    The timing network runs on the control voltage in dB, as in the hardware where
    the capacitor feeds an exponential (dB-linear) VCA. Everything is zero-latency,
    so the dry/wet mix never comb-filters.
*/
class GlueCompressor
{
public:
    static constexpr int numAttacks = 6, numReleases = 5, numRatios = 3;
    static constexpr int autoRelease = 4;

    /** A threshold of 0 dB corresponds to this level (0 VU alignment). */
    static constexpr float referenceDbFS = -18.0f;

    struct Parameters
    {
        float thresholdDb = 0.0f;
        int   ratio = 1, attack = 4, release = autoRelease; // indices into the stepped values
        float makeUpDb = 0.0f;
        float sidechainHz = 20.0f;
        float mix = 1.0f;
        bool  midSide = false;
        bool  softClip = false;
    };

    void prepare (double newSampleRate);
    void reset();
    void setParameters (const Parameters&) noexcept;

    /** Processes in place. Pass nullptr as `right` for mono. */
    void process (float* left, float* right, int numSamples) noexcept;

    /** Largest gain reduction in the last block, as a positive dB value. */
    float getBlockGainReduction() const noexcept { return blockGainReduction; }

private:
    struct Detector
    {
        float peak = 0.0f; // rectifier, linear
        float gr = 0.0f;   // control voltage, dB of gain reduction
        float slow = 0.0f; // second capacitor, used by auto release only
    };

    struct DcBlocker { float x1 = 0.0f, y1 = 0.0f; };

    float coefficientFor (double seconds) const noexcept;
    float computeTarget (Detector&, float rectified, float thresholdDb) const noexcept;
    void  advance (Detector&, float target) const noexcept;
    float colour (int channel, float x, float amount) noexcept;

    double sampleRate = 44100.0;
    Parameters params;

    SidechainFilter filter;
    std::array<Detector, 2> detectors;
    std::array<DcBlocker, 2> dcBlockers;

    float slope = 0.75f, knee = 4.0f;
    float peakDecay = 0.0f, attackCoeff = 0.0f, releaseCoeff = 0.0f;
    float autoFastCoeff = 0.0f, autoChargeCoeff = 0.0f, autoSlowCoeff = 0.0f, dcCoeff = 0.0f;

    juce::SmoothedValue<float> threshold, makeUp, mix, midSide, clip, cutoff;
    float blockGainReduction = 0.0f;
    bool  firstUpdate = true;
};
