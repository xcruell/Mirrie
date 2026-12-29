#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// A dive into a fractal that never ends: each level has a shape of its own and opens onto the next one.
class FractalRules : public StyleRules
{
public:
    explicit FractalRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    SeededRandom m_random;
    Palette m_palette;
    Drift m_winding;
    Drift m_turning;
    Drift m_bands;
    Drift m_color;
    Drift m_darkness;
    Stroke m_low;
    Stroke m_drop;
    // In levels.
    double m_depth{};
    float m_speed{0.1f};
    float m_turn{};
    float m_wobble{};
    float m_pulse{};
    float m_time{};
    float m_shapes{};
    float m_ribbons{};
};

} // namespace mirrie
