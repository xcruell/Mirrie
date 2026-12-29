#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// A battle between two fleets, far out in space. High tones fire, strokes hit, and at a drop something large
// blows up. The camera circles through it slowly, so that one can take it in.
class WarRules : public StyleRules
{
public:
    explicit WarRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    struct Blast
    {
        // Which ship is hit, and where on it.
        float ship{};
        float place{};
        float strength{};
        // From 0 to 1, then it is over.
        float age{1};
    };

    void Hit(float strength);

    SeededRandom m_random;
    Palette m_palette;
    Drift m_color;
    Drift m_clouds;
    std::array<Blast, 4> m_blasts;
    size_t m_nextBlast{};
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    float m_time{};
    float m_seed{};
    float m_fire{};
    float m_volley{};
    float m_shake{};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
