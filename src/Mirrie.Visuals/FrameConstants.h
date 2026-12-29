#pragma once

#include <array>
#include <cstdint>

#include "Styles/StageValues.h"

namespace mirrie
{

// What all shaders know. Mirrors the buffer in shaders/Frame.hlsli.
struct FrameConstants
{
    StageValues stages;
    float time{};
    // How much of the finished picture can be seen.
    float light{1};
    std::array<float, 2> size{};
    std::array<float, 2> shownSize{};
    float stepShare{};
    float shownSeconds{};
    uint32_t step{};
    uint32_t shownNumber{};
    uint32_t isGuarded{1};
    float end{};
};
// Ten and five colors of four numbers, twenty-eight single numbers, and the twelve from here.
static_assert(sizeof(FrameConstants) == (15 * 4 + 28 + 12) * sizeof(float));

} // namespace mirrie
