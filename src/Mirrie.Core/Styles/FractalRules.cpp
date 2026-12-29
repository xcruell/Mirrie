#include "Styles/FractalRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// How many times as large as the next level each one is. As in FractalSource.hlsl.
const float LevelGrowth = std::log(3.6f);
// Whole numbers of levels that no shader can tell apart, so that the numbers stay small.
constexpr double Levels = 4096;

} // namespace

FractalRules::FractalRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_winding{m_random}, m_turning{m_random}, m_bands{m_random},
      m_color{m_random}, m_darkness{m_random}, m_time{m_random.Between(0, 500)},
      m_shapes{static_cast<float>(m_random.Whole(0, 100000))},
      m_ribbons{static_cast<float>(m_random.Whole(2, 5))}
{
}

StageValues FractalRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 1.1f * trip;
    m_time += StepSeconds * (0.5f + 0.9f * music.mid);
    if (m_low.Follow(music.lowOnset) > 0)
    {
        m_pulse = 1;
    }
    m_pulse *= 0.92f;
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
    }
    // Nearly stops before the drop, and then falls.
    float speed =
        (0.07f + 0.16f * music.longLoudness * music.intensity + 0.12f * music.bass + 0.1f * m_pulse) *
        wildness;
    speed *= 1 - 0.6f * music.buildUp * music.buildUp;
    speed += 0.9f * music.drop * music.drop * wildness;
    m_speed = std::lerp(m_speed, speed, 0.05f);
    const float dive = m_speed * StepSeconds;
    m_depth = std::fmod(m_depth + dive, Levels);
    const float winding = (m_winding.Step() - 0.5f) * 2.4f * (0.4f + trip);
    const float turn = ((m_turning.Step() - 0.5f) * 0.35f + 0.25f * music.buildUp) * wildness * StepSeconds;
    m_turn += turn;
    m_wobble = std::lerp(m_wobble, 0.04f + 0.1f * music.bass + 0.1f * trip * music.mid, 0.04f);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {static_cast<float>(m_depth), m_turn, m_time, dive};
    // What a point moves in one step: outward by the dive, and around by turn and winding.
    const float zoom = dive * LevelGrowth;
    values.source[1] = {winding, m_shapes, m_color.Step(), zoom};
    values.source[2] = {m_wobble, 0.012f * (music.bass - 0.5f), 0.03f + 0.09f * m_bands.Step(),
                        0.35f * music.highOnset};
    values.source[3] = {0.7f * m_pulse * music.intensity + 0.5f * music.drop,
                        0.25f + 0.5f * m_darkness.Step(), 0.3f * music.buildUp + 0.6f * music.drop, turn};
    values.source[4] = {m_ribbons, m_time * 0.4f, 0, 0};

    values.keep = 0.78f + 0.1f * trip;
    values.trail = 0.35f + 0.4f * trip;
    values.detail = 0.2f;
    values.hueTurn = 0.006f * trip * music.mid;
    values.glow = 0.4f + 0.3f * music.drop + 0.15f * music.intensity;
    values.contrast = 1.15f;
    values.saturation = 1.12f;
    values.colorSplit = (0.001f + 0.004f * music.lowOnset * trip + 0.002f * music.drop) * wildness;
    values.rayLight = 0.08f + 0.3f * music.buildUp + 0.2f * music.drop;
    values.streakLight = 0.04f + 0.12f * music.drop;
    values.particleShare = 0.05f + 0.08f * music.intensity + 0.15f * music.drop;
    values.particleLight = 0.6f + 0.7f * music.high + 1.0f * music.highOnset;
    values.particlePull = 2;
    values.particleDrift = 0.0003f * wildness;
    return values;
}

StageValues FractalRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    const float missing = 1 - share;
    between.source[0][0] -= values.source[0][3] * missing;
    between.source[0][1] -= values.source[3][3] * missing;
    between.source[1][3] *= share;
    between.source[3][3] *= share;
    return between;
}

void FractalRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // The picture falls into itself.
    picture.keep = std::max(picture.keep, 0.93f);
    picture.trail = 1;
    picture.zoom -= 0.003f + own.source[1][3] * 1.5f;
    picture.turn += own.source[3][3] * 3;
    picture.swirl += 0.008f * own.source[1][0];
    picture.detail = std::max(picture.detail, 0.5f);
}

} // namespace mirrie
