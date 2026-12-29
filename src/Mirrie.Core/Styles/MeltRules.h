#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Liquid glass, or oil on water. Unseen fingers stir it, each to a part of the music, and drops fall into it
// with the strokes.
class MeltRules : public StyleRules
{
public:
    explicit MeltRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    struct Stirrer
    {
        float phase{};
        float paceX{};
        float paceY{};
        float x{};
        float y{};
        float turn{};
        float drop{};
    };

    void MoveStirrers(const MusicFeatures& music, float wildness);

    SeededRandom m_random;
    Palette m_palette;
    Drift m_bands;
    Drift m_thickness;
    Drift m_eddies;
    Drift m_size;
    std::array<Stirrer, 4> m_stirrers;
    std::array<std::array<float, 4>, 4> m_pushes{};
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    size_t m_nextDrop{};
    float m_time{};
    float m_seed{};
};

} // namespace mirrie
