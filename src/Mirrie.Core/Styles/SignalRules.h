#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// An old video synthesizer that films its own screen: waves that close to rings, with endless echoes, and
// colors that no longer lie exactly on each other.
class SignalRules : public StyleRules
{
public:
    explicit SignalRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    void ChooseWave();

    SeededRandom m_random;
    Palette m_palette;
    Drift m_zoom;
    Drift m_turn;
    Drift m_size;
    Drift m_first;
    Drift m_second;
    Drift m_third;
    Drift m_color;
    Drift m_inner;
    Drift m_figure;
    Stroke m_low;
    Stroke m_drop;
    float m_corners{};
    float m_dents{};
    float m_mirrors{};
    float m_wantedDents{};
    float m_waveSeconds{};
    // How far the echoes rush outward after a drop.
    float m_rush{};
    float m_pulse{};
    float m_angle{};
    float m_time{};
};

} // namespace mirrie
