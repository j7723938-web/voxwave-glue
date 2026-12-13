#pragma once

#include <array>

/** 12 dB/oct Butterworth high-pass for the detector path.

    Topology-preserving state-variable filter: it stays stable and click-free
    while the cutoff is being automated. Only the detector hears it, the audio
    path is never filtered.
*/
class SidechainFilter
{
public:
    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;
    void setCutoff (float frequencyHz) noexcept;

    float process (int channel, float x) noexcept
    {
        auto& s = state[(size_t) channel];
        const auto v3 = x - s.ic2;
        const auto v1 = a1 * s.ic1 + a2 * v3;
        const auto v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
        s.ic1 = 2.0f * v1 - s.ic1;
        s.ic2 = 2.0f * v2 - s.ic2;
        return x - k * v1 - v2;
    }

    /** Non-finite if the filter has been fed NaN or Inf. */
    float getStateSum() const noexcept
    {
        return state[0].ic1 + state[0].ic2 + state[1].ic1 + state[1].ic2;
    }

private:
    struct State { float ic1 = 0.0f, ic2 = 0.0f; };

    static constexpr float k = 1.41421356f; // 1/Q, Butterworth

    std::array<State, 2> state;
    double sampleRate = 44100.0;
    float cutoff = -1.0f;
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
};
