#include "Styles/Variation.h"

#include "Styles/SeededRandom.h"

namespace mirrie
{

std::optional<StyleId> CompanionOf(const Variation& variation) noexcept
{
    if (variation.mixing == Mixing::Chosen)
    {
        return variation.companion == variation.style ? std::nullopt : std::optional{variation.companion};
    }
    // Two styles are something special, so most pictures belong to one.
    constexpr float MixedShare = 0.4f;
    SeededRandom random{~variation.seed};
    if (variation.mixing == Mixing::Never || random.Share() > MixedShare)
    {
        return std::nullopt;
    }
    const std::span<const Style> styles = AllStyles();
    const StyleId companion =
        styles[static_cast<size_t>(random.Whole(0, static_cast<int>(styles.size()) - 1))].id;
    return companion == variation.style ? std::nullopt : std::optional{companion};
}

uint64_t SeedFor(std::wstring_view songName) noexcept
{
    // FNV-1a
    uint64_t seed = 14695981039346656037ull;
    for (const wchar_t letter : songName)
    {
        seed = (seed ^ letter) * 1099511628211ull;
    }
    return seed;
}

} // namespace mirrie
