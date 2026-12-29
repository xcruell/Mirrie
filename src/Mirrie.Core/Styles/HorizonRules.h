#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// A black hole that bends the light around it. The disk of glowing matter plays the music, low tones close to
// the hole, and a drop sends beams out of its poles.
class HorizonRules : public StyleRules
{
public:
    explicit HorizonRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    // A bright spot that circles in the disk.
    struct Flare
    {
        float place{};
        float strength{};
    };

    SeededRandom m_random;
    Palette m_palette;
    Drift m_height;
    Drift m_distance;
    Drift m_roll;
    Drift m_width;
    Drift m_color;
    std::array<Flare, 4> m_flares;
    size_t m_nextFlare{};
    Stroke m_low;
    Stroke m_drop;
    float m_time{};
    float m_orbit{};
    float m_tilt{0.2f};
    float m_away{12};
    float m_jet{};
    float m_pulse{};
    float m_turnSide{1};
    // What the source had one step before, and what it has now.
    decltype(StageValues::source) m_before{};
    decltype(StageValues::source) m_now{};
};

} // namespace mirrie
