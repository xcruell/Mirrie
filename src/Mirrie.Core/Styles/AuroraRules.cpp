#include "Styles/AuroraRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// Of the view, in radians above the horizon.
constexpr float LowestView = 0.55f;
constexpr float Zenith = 1.52f;

} // namespace

AuroraRules::AuroraRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_folds{m_random}, m_sharpness{m_random}, m_scale{m_random},
      m_rays{m_random}, m_height{m_random}, m_view{m_random}, m_color{m_random},
      m_direction{m_random.Between(0, 6.283f)}, m_time{m_random.Between(0, 500)},
      m_offset{m_random.Between(0, 16)}
{
    m_camera[2] = LowestView;
}

void AuroraRules::SendSurges(const MusicFeatures& music)
{
    for (Surge& surge : m_surges)
    {
        surge.place = std::fmod(surge.place + surge.speed * StepSeconds + 1, 1.0f);
        surge.strength *= 0.982f;
    }
    if (const float stroke = m_low.Follow(music.lowOnset); stroke > 0)
    {
        const float direction = m_random.Share() < 0.5f ? -1.0f : 1.0f;
        m_surges[m_nextSurge] = {m_random.Share(), stroke, direction * m_random.Between(0.08f, 0.25f)};
        m_nextSurge = (m_nextSurge + 1) % m_surges.size();
    }
}

StageValues AuroraRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.5f + trip;
    const float timePassed =
        StepSeconds * (0.5f + 1.3f * music.mid + 2.2f * music.drop + 0.8f * music.bass) * wildness;
    m_time += timePassed;
    SendSurges(music);
    if (m_drop.Follow(music.drop) > 0)
    {
        m_ascent = 1;
        m_palette.Change(m_random);
    }
    m_ascent *= std::exp(-StepSeconds / 9);

    m_meteor += StepSeconds / 0.9f;
    if (m_high.Follow(music.highOnset) > 0 && m_meteor > 6 && m_random.Share() < 0.15f)
    {
        m_meteor = 0;
        const float side = m_random.Share() < 0.5f ? -1.0f : 1.0f;
        m_meteorWay = {side * m_random.Between(0.1f, 0.8f), m_random.Between(-0.48f, -0.2f),
                       -side * m_random.Between(0.3f, 0.7f), m_random.Between(0.08f, 0.3f)};
    }

    const std::array<float, 4> before = m_camera;
    m_speed = std::lerp(m_speed, (0.1f + 0.4f * music.longLoudness + 0.5f * music.bass) * wildness, 0.02f);
    m_direction += 0.03f * StepSeconds * std::sin(m_time * 0.05f);
    m_camera[0] += std::sin(m_direction) * m_speed * StepSeconds;
    m_camera[1] += std::cos(m_direction) * m_speed * StepSeconds;
    // Looks up slowly while the tension rises, and lets the view sink again afterwards.
    const float up = std::clamp(m_view.Step() * 0.45f + 0.35f * music.buildUp + m_ascent, 0.0f, 1.0f);
    m_camera[2] = std::lerp(m_camera[2], std::lerp(LowestView, Zenith, up), 0.006f + 0.02f * m_ascent);
    m_camera[3] += (0.012f + 0.05f * m_ascent) * wildness * std::sin(m_time * 0.04f) * StepSeconds;

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = m_camera;
    values.source[1] = before;
    values.source[2] = {m_time, timePassed, 0.5f + 1.3f * m_folds.Step() * (0.6f + 0.6f * trip),
                        0.8f + 1.1f * m_scale.Step()};
    values.source[3] = {0.25f + 0.65f * m_rays.Step(), 1.1f + 1.6f * m_height.Step() + 0.6f * music.drop,
                        0.3f + 0.6f * music.bass, 130 + 260 * m_sharpness.Step()};
    for (size_t index = 0; index < m_surges.size(); ++index)
    {
        values.source[4][index] = m_surges[index].place;
        values.source[5][index] = m_surges[index].strength;
    }
    values.source[6] = {m_color.Step(), 1.5f + 0.8f * music.intensity, 0.5f + 0.7f * music.longLoudness,
                        m_offset};

    values.source[7] = m_meteorWay;
    values.source[8] = {m_meteor, 0, 0, 0};

    values.keep = 0.8f + 0.1f * trip;
    values.flow = (0.0004f + 0.0012f * music.mid) * wildness;
    values.flowScale = 1.6f;
    values.detail = 0.12f;
    values.hueTurn = 0.004f * trip * music.high;
    values.glow = 0.55f + 0.2f * music.intensity + 0.3f * music.drop;
    values.glowWidth = 0.7f;
    values.contrast = 1.1f;
    values.saturation = 1.1f;
    values.rayLight = 0.08f + 0.5f * m_ascent + 0.2f * music.buildUp;
    values.streakLight = 0.03f + 0.1f * music.drop;
    values.particleShare = 0.05f + 0.06f * music.intensity + 0.2f * m_ascent;
    values.particleLight = 0.5f + 0.7f * music.high + 1.2f * music.highOnset;
    values.particleSize = 0.0014f;
    values.particlePull = 0.8f;
    values.particleDrift = (0.0002f + 0.0006f * music.mid) * wildness;
    values.colorSplit = 0.0008f + 0.003f * music.drop * trip;
    return values;
}

StageValues AuroraRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    for (size_t index = 0; index < m_camera.size(); ++index)
    {
        between.source[0][index] = std::lerp(values.source[1][index], values.source[0][index], share);
    }
    between.source[2][0] -= values.source[2][1] * (1 - share);
    return between;
}

void AuroraRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Light hangs in the air and fades slowly.
    picture.keep = std::max(picture.keep, 0.93f);
    picture.trail = std::max(picture.trail, 0.8f);
    picture.flow += own.flow * 2;
    picture.flowScale = own.flowScale;
    picture.glow = std::max(picture.glow, own.glow + 0.2f);
    picture.glowWidth = own.glowWidth;
    picture.rayLight += own.rayLight + 0.15f;
}

} // namespace mirrie
