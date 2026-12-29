#include "Styles/MeltRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

MeltRules::MeltRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_bands{m_random}, m_thickness{m_random}, m_eddies{m_random},
      m_size{m_random}, m_time{m_random.Between(0, 500)}, m_seed{m_random.Between(0, 60)}
{
    for (Stirrer& stirrer : m_stirrers)
    {
        stirrer.phase = m_random.Between(0, 100);
        stirrer.paceX = m_random.Between(0.7f, 1.4f);
        stirrer.paceY = m_random.Between(0.7f, 1.4f);
        stirrer.turn = m_random.Share() < 0.5f ? -1.0f : 1.0f;
    }
}

void MeltRules::MoveStirrers(const MusicFeatures& music, float wildness)
{
    const std::array<float, 4> strengths{music.bass, music.mid, music.high, music.loudness};
    if (const float stroke = std::max(m_low.Follow(music.lowOnset), 0.6f * m_mid.Follow(music.midOnset));
        stroke > 0)
    {
        Stirrer& next = m_stirrers[m_nextDrop];
        next.drop = stroke;
        // Turns the other way from now on, so that no eddy lasts forever.
        next.turn = -next.turn;
        m_nextDrop = (m_nextDrop + 1) % m_stirrers.size();
    }
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
        for (Stirrer& stirrer : m_stirrers)
        {
            stirrer.drop = 1;
        }
    }
    for (size_t index = 0; index < m_stirrers.size(); ++index)
    {
        Stirrer& stirrer = m_stirrers[index];
        stirrer.phase += (0.15f + 0.6f * strengths[index] + 0.7f * music.drop) * wildness * StepSeconds;
        const float x = 0.72f * std::sin(stirrer.phase * stirrer.paceX) +
                        0.15f * std::sin(stirrer.phase * 2.7f + stirrer.paceY);
        const float y = 0.38f * std::cos(stirrer.phase * stirrer.paceY + stirrer.paceX * 5);
        // The first step begins where the stirrer is.
        const bool isKnown = stirrer.x != 0 || stirrer.y != 0;
        m_pushes[index] = {x, y, isKnown ? x - stirrer.x : 0, isKnown ? y - stirrer.y : 0};
        stirrer.x = x;
        stirrer.y = y;
        stirrer.drop *= 0.95f;
    }
}

StageValues MeltRules::Step(const MusicFeatures& music, float trip)
{
    // Heavy oil: at rest it hardly moves, and even at its wildest one can follow every fold.
    const float wildness = 0.12f + 0.55f * trip;
    m_time += StepSeconds * (0.15f + 0.5f * music.loudness * trip);
    MoveStirrers(music, wildness);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_seed, 0.985f + 0.012f * trip, (0.04f + 0.16f * m_eddies.Step()) * wildness};
    const float size = m_size.Step();
    values.source[1] = {(0.00004f + 0.00012f * music.mid + 0.00012f * music.drop) * wildness,
                        1.2f + 2.4f * size, 0.0018f + 0.0022f * music.loudness, 2 + 6 * music.high};
    values.source[2] = {0.7f + 2.6f * m_bands.Step(), 0.15f + 0.5f * m_thickness.Step(),
                        0.5f + 0.9f * music.high + 0.7f * music.highOnset, 1.2f + 0.7f * music.intensity};
    for (size_t index = 0; index < m_stirrers.size(); ++index)
    {
        const Stirrer& stirrer = m_stirrers[index];
        values.source[3 + index] = m_pushes[index];
        values.source[7][index] = stirrer.turn * (0.0015f + 0.014f * stirrer.drop) * wildness;
        values.source[8][index] = 0.1f + 0.08f * static_cast<float>(index % 2) + 0.06f * stirrer.drop;
        values.source[9][index] = 0.12f * stirrer.drop * stirrer.drop;
    }

    values.keep = 0.72f + 0.12f * trip;
    values.detail = 0.25f;
    values.trail = 0.6f + 0.4f * trip;
    values.hueTurn = 0.006f * trip * music.mid;
    values.glow = 0.3f + 0.35f * music.drop + 0.1f * music.intensity;
    values.contrast = 1.15f;
    values.saturation = 1.1f;
    values.colorSplit = (0.001f + 0.004f * music.lowOnset * trip) * wildness;
    values.streakLight = 0.05f + 0.15f * music.drop + 0.06f * music.highOnset;
    values.rayLight = 0.05f * music.buildUp;
    values.particleShare = 0.02f + 0.05f * music.intensity + 0.1f * music.drop;
    values.particleLight = 0.5f + 0.7f * music.high + 0.8f * music.highOnset;
    values.particlePull = 1.2f;
    values.particleDrift = 0.0002f * wildness;
    return values;
}

StageValues MeltRules::Between(const StageValues& values, float) const
{
    // The film itself knows how far it has flowed.
    return values;
}

void MeltRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Everything becomes soft and runs.
    picture.keep = std::max(picture.keep, 0.94f);
    picture.trail = 1;
    picture.flow += 0.0022f + own.source[1][0] * 25;
    picture.flowScale = own.source[1][1];
    picture.hueTurn += own.hueTurn;
    picture.detail = std::max(picture.detail, 0.4f);
}

} // namespace mirrie
