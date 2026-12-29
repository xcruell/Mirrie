#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// A living reef: corals, veins and mazes that push each other away, along currents or freely, fine or large.
// Which of them grow depends on rules that the music and the time change.
class GrowthRules : public StyleRules
{
public:
    // How often the colony grows in one step of the pictures.
    static constexpr int RoundsPerStep = 12;

    explicit GrowthRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    // A ring that spreads from here, eats what is inside, and leaves new life behind.
    struct Wave
    {
        float x{};
        float y{};
        float radius{};
        float speed{};
        float strength{};
    };

    void ChooseKind();
    void SpreadWaves(const MusicFeatures& music, float trip);

    SeededRandom m_random;
    Palette m_palette;
    Drift m_zoom;
    Drift m_turn;
    Drift m_variety;
    Drift m_color;
    Drift m_relief;
    Drift m_grain;
    Drift m_size;
    Drift m_rings;
    std::array<Wave, 4> m_waves;
    size_t m_nextWave{};
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    size_t m_kind{};
    float m_kindSeconds{};
    float m_longestKind{};
    float m_feed{};
    float m_kill{};
    float m_pulse{};
    float m_time{};
    float m_seed{};
};

} // namespace mirrie
