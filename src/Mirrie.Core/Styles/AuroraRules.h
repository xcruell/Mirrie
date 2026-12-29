#pragma once

#include "Styles/Drift.h"
#include "Styles/Palette.h"
#include "Styles/Stroke.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// Northern lights: folded curtains high above, calm by nature. Strokes run along them, and at a drop one
// looks straight up, where all rays meet.
class AuroraRules : public StyleRules
{
public:
    explicit AuroraRules(uint64_t seed);

    [[nodiscard]] StageValues Step(const MusicFeatures& music, float trip) override;
    [[nodiscard]] StageValues Between(const StageValues& values, float share) const override;
    void AddTo(StageValues& picture, const StageValues& own) const override;

private:
    struct Surge
    {
        float place{};
        float strength{};
        float speed{};
    };

    void SendSurges(const MusicFeatures& music);

    SeededRandom m_random;
    Palette m_palette;
    Drift m_folds;
    Drift m_sharpness;
    Drift m_scale;
    Drift m_rays;
    Drift m_height;
    Drift m_view;
    Drift m_color;
    std::array<Surge, 4> m_surges;
    size_t m_nextSurge{};
    Stroke m_low;
    Stroke m_high;
    Stroke m_drop;
    std::array<float, 4> m_camera{};
    float m_direction{};
    float m_speed{};
    // How far a shooting star has come, 1 or more if there is none, and its way across the picture.
    float m_meteor{2};
    std::array<float, 4> m_meteorWay{};
    float m_ascent{};
    float m_time{};
    float m_offset{};
};

} // namespace mirrie
