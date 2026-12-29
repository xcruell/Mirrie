#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Deep sea: jellyfish that glow by themselves swim with the beat, and trail threads of light behind them.
class AbyssRules : public StyleRules
{
public:
    explicit AbyssRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    struct Jelly
    {
        float x{};
        float y{};
        float size{};
        // Of its swimming, one stroke for each whole turn.
        float phase{};
        float direction{};
        float speed{};
        float glow{0.3f};
        float pace{};
    };

    [[nodiscard]] Jelly Arrive(bool isAnywhere);
    void Swim(const MusicFeatures& music, float wildness);

    SeededRandom m_random;
    Palette m_palette;
    Drift m_shafts;
    Drift m_color;
    std::array<Jelly, 6> m_jellies;
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    float m_time{};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
