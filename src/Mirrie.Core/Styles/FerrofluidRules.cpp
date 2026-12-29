#include "Styles/FerrofluidRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

FerrofluidRules::FerrofluidRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_tilt{m_random}, m_distance{m_random}, m_size{m_random},
      m_color{m_random}, m_time{m_random.Between(0, 300)}, m_turn{m_random.Between(0, 6.283f)}
{
    for (Magnet& magnet : m_magnets)
    {
        magnet = {m_random.Between(0, 100), m_random.Between(0.6f, 1.3f), m_random.Between(0.6f, 1.3f), 0.3f};
    }
}

StageValues FerrofluidRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.4f + 1.2f * trip;
    m_time += StepSeconds * (0.4f + 0.6f * music.loudness);
    if (const float stroke = m_low.Follow(music.lowOnset); stroke > 0)
    {
        m_pulse = std::max(m_pulse, stroke);
    }
    m_pulse *= 0.93f;
    if (m_mid.Follow(music.midOnset) > 0)
    {
        m_magnets[static_cast<size_t>(m_random.Whole(0, 2))].strength += 0.25f;
    }
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
    }
    m_turn += (0.05f + 0.12f * music.mid + 0.25f * music.drop) * wildness * StepSeconds;
    // The liquid is heavy: it follows, and never jumps.
    const float height = 0.16f + 0.34f * music.bass + 0.2f * m_pulse + 0.35f * music.drop;
    m_height = std::lerp(m_height, height * (0.7f + 0.5f * trip), 0.12f);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_height, 0.26f + 0.16f * m_size.Step(), m_color.Step()};
    const std::array<float, 3> strengths{music.bass, music.mid, music.high};
    for (size_t index = 0; index < m_magnets.size(); ++index)
    {
        Magnet& magnet = m_magnets[index];
        magnet.phase += (0.12f + 0.25f * strengths[index]) * wildness * StepSeconds;
        magnet.strength =
            std::lerp(magnet.strength, 0.35f + 0.75f * strengths[index] + 0.5f * music.drop, 0.05f);
        const float reach = index == 0 ? 0.5f : 1.7f;
        values.source[1 + index] = {reach * std::sin(magnet.phase * magnet.paceX),
                                    reach * std::cos(magnet.phase * magnet.paceY + 1), magnet.strength,
                                    0.95f + 0.35f * static_cast<float>(index == 0)};
    }
    values.source[4] = {m_turn, 0.42f + 0.6f * m_tilt.Step(),
                        3.4f + 1.5f * m_distance.Step() - 0.5f * music.drop, 0};
    values.source[5] = {0.5f + 0.7f * music.intensity, music.highOnset, m_pulse, 0};

    values.keep = 0.55f + 0.2f * trip;
    values.trail = 0.2f + 0.3f * trip;
    values.detail = 0.15f;
    values.glow = 0.42f + 0.2f * music.intensity + 0.3f * music.drop;
    values.contrast = 1.18f;
    values.saturation = 1.12f;
    values.colorSplit = (0.0008f + 0.003f * music.lowOnset * trip) * wildness;
    values.streakLight = 0.12f + 0.15f * music.drop + 0.08f * music.highOnset;
    values.rayLight = 0.03f + 0.1f * music.buildUp;
    values.particleShare = 0.015f + 0.015f * music.intensity + 0.05f * music.drop;
    values.particleLight = 0.4f + 0.7f * music.high + 0.7f * music.highOnset;
    values.particleDrift = 0.0006f * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues FerrofluidRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void FerrofluidRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Edges are drawn out into points.
    picture.keep = std::max(picture.keep, 0.92f);
    picture.trail = 1;
    picture.detail = std::max(picture.detail, 0.9f);
    picture.zoom += 0.004f * m_pulse;
    picture.flow += 0.0015f;
    picture.streakLight += own.streakLight;
}

} // namespace mirrie
