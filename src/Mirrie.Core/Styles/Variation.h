#pragma once

#include <cstdint>
#include <string_view>

#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Whether a second style works on the picture as well.
enum class Mixing
{
    // The seed decides.
    ByChance,
    Never,
    Chosen,
};

// Everything that makes a picture unique apart from the music.
struct Variation
{
    static constexpr float CalmestTrip = 0;
    static constexpr float WildestTrip = 1;

    StyleId style{StyleId::Aurora};
    uint64_t seed{};
    // From relaxed to completely over the top.
    float trip{0.5f};
    Mixing mixing{Mixing::ByChance};
    // Only if it is chosen.
    StyleId companion{StyleId::LiquidCrystal};
    // Counts what the user has asked for. Another one starts anew, even if everything else is the same as
    // before, because the director may have moved on meanwhile.
    uint32_t request{};
};

// The second style, if there is one.
[[nodiscard]] std::optional<StyleId> CompanionOf(const Variation& variation) noexcept;

// So that a song looks the same each time, until the user wants something else.
[[nodiscard]] uint64_t SeedFor(std::wstring_view songName) noexcept;

} // namespace mirrie
