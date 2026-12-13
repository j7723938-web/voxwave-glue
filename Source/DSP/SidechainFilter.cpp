#include "SidechainFilter.h"

#include <cmath>

void SidechainFilter::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    cutoff = -1.0f; // forces the next setCutoff() to recalculate
    reset();
}

void SidechainFilter::reset() noexcept
{
    state = {};
}

void SidechainFilter::setCutoff (float frequencyHz) noexcept
{
    if (std::abs (frequencyHz - cutoff) < 1.0e-4f)
        return;

    cutoff = frequencyHz;

    const auto g = (float) std::tan (3.14159265358979 * (double) frequencyHz / sampleRate);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}
