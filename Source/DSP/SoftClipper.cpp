#include "SoftClipper.h"

#include <cmath>

float SoftClipper::shape (float x) noexcept
{
    constexpr auto range = ceiling - threshold;
    const auto excess = std::abs (x) - threshold;
    return std::copysign (threshold + range * std::tanh (excess / range), x);
}
