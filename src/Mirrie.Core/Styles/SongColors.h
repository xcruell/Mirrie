#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "Styles/StageValues.h"

namespace mirrie
{

// Colors that take the place of the ones a style chooses, in the same order as StageValues::palette.
using SongColors = std::array<Color, 5>;

// The ones that a cover is remembered for. pixels are BGRA, without gaps between the rows. Empty if there is
// nearly no color in it.
[[nodiscard]] std::optional<SongColors> ColorsOf(std::span<const uint8_t> pixels);

// A color as programs use it, and neighbors that suit it.
[[nodiscard]] SongColors ColorsAround(uint8_t red, uint8_t green, uint8_t blue) noexcept;

} // namespace mirrie
