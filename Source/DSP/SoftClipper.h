#pragma once

/** Output soft clipper.

    Bit-transparent up to +0.5 dBFS. Above that a tanh curve with matching slope
    takes over and approaches the ceiling of +2 dBFS.
*/
class SoftClipper
{
public:
    static constexpr float threshold = 1.05925373f; // +0.5 dBFS
    static constexpr float ceiling   = 1.25892541f; // +2.0 dBFS

    static float process (float x) noexcept
    {
        if (x >= -threshold && x <= threshold)
            return x;

        return shape (x);
    }

private:
    static float shape (float x) noexcept;
};
