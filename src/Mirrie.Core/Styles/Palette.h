#pragma once

#include <array>

#include "Styles/SeededRandom.h"
#include "Styles/StageValues.h"

namespace mirrie
{

// Colors that belong together. Slowly wanders through the color circle, and goes over into another one
// without a jump.
class Palette
{
public:
    explicit Palette(SeededRandom& random) noexcept;

    // Chooses other colors. The old ones turn into them over the next seconds.
    void Change(SeededRandom& random) noexcept;
    // warmth from 0 to 1 moves the colors from cold to warm ones.
    [[nodiscard]] std::array<Color, 5> Step(float warmth) noexcept;

private:
    struct Scheme
    {
        // In radians.
        float hue{};
        std::array<float, 3> distances{};
        // Of the three colors, in the color space Oklch.
        std::array<float, 3> lightnesses{};
        float chroma{};
    };

    [[nodiscard]] static Scheme Choose(SeededRandom& random, float hue) noexcept;

    Scheme m_present;
    Scheme m_target;
    float m_drift{};
};

// The color in linear light that looks as bright and colorful as this, or the nearest one a screen can show.
[[nodiscard]] Color FromOklch(float lightness, float chroma, float hue) noexcept;

} // namespace mirrie
