#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Black, mirroring liquid that magnets pull into spikes. Each spike listens to a tone of its own, and the
// magnets wander below the surface.
class FerrofluidRules : public StyleRules
{
public:
    explicit FerrofluidRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    struct Magnet
    {
        float phase{};
        float paceX{};
        float paceY{};
        float strength{0.3f};
    };

    SeededRandom m_random;
    Palette m_palette;
    Drift m_tilt;
    Drift m_distance;
    Drift m_size;
    Drift m_color;
    std::array<Magnet, 3> m_magnets;
    Stroke m_low;
    Stroke m_mid;
    Stroke m_drop;
    float m_time{};
    float m_turn{};
    float m_height{0.2f};
    float m_pulse{};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
