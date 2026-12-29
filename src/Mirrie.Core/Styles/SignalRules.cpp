#include "Styles/SignalRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

SignalRules::SignalRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_zoom{m_random}, m_turn{m_random}, m_size{m_random},
      m_first{m_random}, m_second{m_random}, m_third{m_random}, m_color{m_random}, m_inner{m_random},
      m_figure{m_random}, m_time{m_random.Between(0, 500)}
{
    ChooseWave();
    m_dents = m_wantedDents;
}

void SignalRules::ChooseWave()
{
    m_corners = static_cast<float>(m_random.Whole(2, 7));
    m_wantedDents = m_random.Between(0.05f, 0.4f);
    m_mirrors = static_cast<float>(m_random.Whole(1, 4));
    m_waveSeconds = m_random.Between(9, 20);
}

StageValues SignalRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 1.1f * trip;
    const float timePassed = StepSeconds * (0.8f + 0.9f * music.loudness);
    m_time += timePassed;
    m_waveSeconds -= StepSeconds;
    if (m_low.Follow(music.lowOnset) > 0)
    {
        m_pulse = 1;
    }
    m_pulse *= 0.92f;
    if (m_drop.Follow(music.drop) > 0)
    {
        m_rush = 1;
        m_waveSeconds = 0;
        m_palette.Change(m_random);
    }
    m_rush *= std::exp(-StepSeconds / 1.2f);
    if (m_waveSeconds <= 0)
    {
        ChooseWave();
    }
    // One wave bends into the next.
    m_dents = std::lerp(m_dents, m_wantedDents, 0.02f);
    m_angle += (0.25f + 0.35f * music.mid) * wildness * StepSeconds * std::sin(m_time * 0.11f);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_angle, timePassed, 0};
    values.source[1] = {m_corners, m_dents, 0.13f + 0.16f * m_size.Step() + 0.03f * m_pulse, m_mirrors};
    values.source[2] = {(0.05f + 0.12f * music.loudness) * wildness, 1.6f * m_inner.Step(), m_figure.Step(),
                        0.6f + 0.6f * music.intensity};
    values.source[3] = {3 + 14 * m_first.Step(), 2 + 9 * m_second.Step(), 6 + 22 * m_third.Step(),
                        m_color.Step()};
    values.source[4] = {0.1f * std::sin(m_time * 0.23f), 0.05f * std::cos(m_time * 0.19f),
                        0.7f + 1.1f * music.loudness + 0.9f * m_pulse, 0.5f * music.highOnset};

    // The camera in front of its own screen.
    const float zoom = m_zoom.Step();
    values.zoom = (0.006f + 0.02f * zoom + 0.01f * m_pulse * trip + 0.03f * m_rush) * (0.6f + 0.6f * trip);
    values.turn = (m_turn.Step() - 0.5f) * 0.05f * wildness;
    values.keep = 0.9f + 0.05f * trip;
    values.trail = 1;
    values.detail = 0.45f;
    values.hueTurn = 0.02f + 0.05f * trip * music.mid;
    values.scanlines = 0.45f;
    values.flow = 0.0006f * wildness;
    values.glow = 0.55f + 0.3f * music.drop + 0.15f * music.intensity;
    values.glowWidth = 0.55f;
    values.contrast = 1.12f;
    values.saturation = 1.15f;
    values.colorSplit = (0.003f + 0.004f * music.lowOnset + 0.006f * m_rush) * wildness;
    values.streakLight = 0.08f + 0.2f * music.drop;
    values.rayLight = 0.03f;
    values.particleShare = 0.015f + 0.03f * music.intensity;
    values.particleLight = 0.4f + 0.6f * music.highOnset;
    values.particleDrift = 0.0008f * wildness;
    return values;
}

StageValues SignalRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source[0][0] -= values.source[0][2] * (1 - share);
    return between;
}

void SignalRules::AddTo(StageValues& picture, const StageValues& own) const
{
    picture.keep = std::max(picture.keep, 0.88f);
    picture.trail = std::max(picture.trail, 0.8f);
    picture.zoom += own.zoom * 0.5f;
    picture.hueTurn += own.hueTurn;
    picture.scanlines = own.scanlines;
    picture.colorSplit = std::max(picture.colorSplit, own.colorSplit);
}

} // namespace mirrie
