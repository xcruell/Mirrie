#pragma once

#include "Styles/StageValues.h"

namespace mirrie
{

// How much the user wants of the light around a picture. 1 is what the style intends, 0 turns it off.
struct Effects
{
    static constexpr float Most = 2;

    float glow{1};
    // Rays and streaks.
    float rays{1};
    float particles{1};

    void ApplyTo(StageValues& values) const noexcept;
};

} // namespace mirrie
