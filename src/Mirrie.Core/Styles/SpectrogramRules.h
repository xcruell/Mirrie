#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// The sound itself, as a modem draws it on the screen of an engineer: every tone leaves a glowing trace. The
// paper it is written on bends into rings and into a landscape.
class SpectrogramRules : public StyleRules
{
public:
    explicit SpectrogramRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    void ChooseLayout();

    SeededRandom m_random;
    Palette m_palette;
    Drift m_span;
    Drift m_color;
    Drift m_relief;
    Drift m_turn;
    Stroke m_low;
    Stroke m_drop;
    // How much of each layout there is, and the one that is wanted.
    std::array<float, 3> m_shares{};
    size_t m_layout{};
    float m_layoutSeconds{};
    float m_longestLayout{};
    float m_angle{};
    float m_time{};
    float m_pulse{};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
