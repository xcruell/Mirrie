#pragma once

#include <array>
#include <cstddef>

namespace mirrie
{

// The pictures develop in steps of this length, no matter how fast the screen is.
inline constexpr int StepsPerSecond = 60;

using Color = std::array<float, 4>;

// What the stages of a picture do during one step. A style is a set of rules that turns music into these.
struct StageValues
{
    // Source. What each value means is up to its shader.
    std::array<std::array<float, 4>, 10> source{};
    // In linear light: the dark of the background, three colors, and the highlights.
    std::array<Color, 5> palette{};

    // Warp, on top of the movement of the source. In parts of the picture height, for each step.
    float zoom{};
    // In radians, everywhere or only near the center.
    float turn{};
    float swirl{};
    // Currents that carry the picture along, and how many of them fit into it.
    float flow{};
    float flowScale{2};

    // Feedback. The share of the old picture that stays.
    float keep{0.9f};
    // How much the old picture is sharpened, so that it does not blur away.
    float detail{0.2f};
    // How far the colors of the old picture turn, in radians.
    float hueTurn{};

    // Disturbance. The size of the torn pieces in parts of the picture height.
    float tearSize{0.3f};
    // The share of the picture that hangs and only keeps sliding.
    float tearShare{};
    // How much farther than normal it slides.
    float tearForce{1};
    // How fast torn pieces find back to the picture, for each step.
    float tearRepair{};

    // Finish.
    float glow{0.5f};
    float contrast{1};
    float saturation{1};
    // How far red and blue lie apart at the edges, in parts of the picture height.
    float colorSplit{};
    // From 0 for a narrow glow to 1 for one across the whole picture.
    float glowWidth{0.62f};
    // Light that spreads away from the center like in dusty air, and to both sides like in a film lens.
    float rayLight{};
    float streakLight{};

    // Particles. The share of all there are, and their size in parts of the picture height.
    float particleShare{};
    float particleSize{0.0016f};
    float particleLight{};
    // How much of the movement of the source they follow, and how far currents of their own carry them.
    float particlePull{1};
    float particleDrift{};

    // Feedback again. From 0 to 1: how much of the old picture may stay where the source shows nothing like
    // it any more. Little for solid things, which would seem to lag behind themselves.
    float trail{1};
    // How much of the picture is still what another style has left behind. It keeps moving with this style
    // and gives way in patches.
    float morph{};

    // Finish again. How clearly one sees the lines of an old television, from 0 to 1.
    float scanlines{};

    // Source again. How much of the cover shows through in the middle, from 0 to 1. The feedback carries it
    // away.
    float cover{};
};

// Source values on the way from one step to the next. Those that jump have begun something new and have no
// way in between.
template <size_t Rows>
[[nodiscard]] std::array<std::array<float, 4>, Rows> MixSource(
    const std::array<std::array<float, 4>, Rows>& from, const std::array<std::array<float, 4>, Rows>& to,
    float share) noexcept
{
    constexpr float FarthestWay = 0.5f;
    std::array<std::array<float, 4>, Rows> mixed = to;
    for (size_t row = 0; row < Rows; ++row)
    {
        for (size_t place = 0; place < 4; ++place)
        {
            const float way = to[row][place] - from[row][place];
            if (way < FarthestWay && way > -FarthestWay)
            {
                mixed[row][place] = from[row][place] + way * share;
            }
        }
    }
    return mixed;
}

} // namespace mirrie
