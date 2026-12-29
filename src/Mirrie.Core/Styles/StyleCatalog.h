#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "Analysis/MusicFeatures.h"
#include "Styles/StageValues.h"

namespace mirrie
{

struct Variation;

enum class StyleId : uint32_t
{
    Aurora,
    Wormhole,
    Melt,
    LiquidCrystal,
    Growth,
    FractalDive,
    Signal,
    EventHorizon,
    WarInSpace,
    Spectrogram,
    Ferrofluid,
    Abyss,
    Datamosh,
};

// The rules of a style, with everything that develops over the time. The same variation and the same music
// always lead to the same values.
class StyleRules
{
public:
    virtual ~StyleRules() = default;
    // One step later. trip as in Variation, because the user may change it at any time.
    [[nodiscard]] virtual StageValues Step(const MusicFeatures& music, float trip) = 0;
    // For a picture on the way to the step that led to these values. share goes from 0 for the step before it
    // to 1.
    [[nodiscard]] virtual StageValues Between(const StageValues& values, float share) const = 0;
    // What this style does to the picture of another one that is mixed with it: only the later stages, such
    // as warp and disturbance. own are the values of its own last step.
    virtual void AddTo(StageValues& picture, const StageValues& own) const = 0;
};

struct Style
{
    StyleId id;
    // Not translated.
    const wchar_t* name;
    std::unique_ptr<StyleRules> (*createRules)(uint64_t seed);
};

// In the order in which they are offered.
[[nodiscard]] std::span<const Style> AllStyles() noexcept;
[[nodiscard]] const Style& StyleWith(StyleId id) noexcept;
[[nodiscard]] std::optional<StyleId> FindStyle(std::wstring_view name) noexcept;

} // namespace mirrie
