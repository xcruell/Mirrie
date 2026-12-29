#include "Styles/WarRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// Until a blast of full strength is gone.
constexpr float BlastSeconds = 3.2f;

} // namespace

WarRules::WarRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_color{m_random}, m_clouds{m_random},
      m_time{m_random.Between(0, 300)}, m_seed{static_cast<float>(m_random.Whole(0, 4000))}
{
}

void WarRules::Hit(float strength)
{
    m_blasts[m_nextBlast] = {static_cast<float>(m_random.Whole(0, 3)),
                             static_cast<float>(m_random.Whole(0, 1000)), strength, 0};
    m_nextBlast = (m_nextBlast + 1) % m_blasts.size();
}

StageValues WarRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 1.1f * trip;
    m_time += StepSeconds * (0.35f + 0.5f * music.loudness + 0.8f * music.drop) * wildness;
    const float stroke = m_low.Follow(music.lowOnset);
    // Not every stroke hits, or nobody would look any more.
    if (stroke > 0 && m_random.Share() < 0.25f + 0.35f * music.intensity)
    {
        Hit(0.35f + 0.4f * stroke);
    }
    if (m_mid.Follow(music.midOnset) > 0)
    {
        m_volley = 1;
    }
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
        Hit(1);
        m_shake = 1;
    }
    m_volley *= 0.94f;
    m_shake *= 0.95f;
    m_fire += StepSeconds * (0.25f + 0.5f * music.high + 0.7f * m_volley + 0.5f * music.intensity) * wildness;

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_seed, m_fire, m_color.Step()};
    values.source[1] = {m_now[0][0], 0.004f * m_shake * trip, m_clouds.Step(), 0};
    values.source[2] = {0.25f + 0.9f * music.high + 0.8f * m_volley, 0.4f + 0.8f * music.bass,
                        0.9f + 0.9f * music.longLoudness, 0};
    for (size_t index = 0; index < m_blasts.size(); ++index)
    {
        Blast& blast = m_blasts[index];
        blast.age = std::min(blast.age + StepSeconds / (BlastSeconds * (0.5f + 0.5f * blast.strength)), 1.0f);
        values.source[3 + index] = {blast.ship, blast.place, blast.strength, blast.age};
    }

    values.keep = 0.6f + 0.2f * trip;
    values.trail = 0.25f + 0.25f * trip;
    values.detail = 0.1f;
    values.zoom = 0.01f * music.drop * music.drop * wildness;
    values.glow = 0.55f + 0.2f * music.intensity + 0.25f * music.drop;
    values.glowWidth = 0.6f;
    values.contrast = 1.18f;
    values.saturation = 1.12f;
    values.colorSplit = (0.0008f + 0.003f * m_shake) * wildness;
    values.streakLight = 0.14f + 0.12f * m_volley + 0.15f * music.drop;
    values.rayLight = 0.03f + 0.1f * music.drop;
    // Debris.
    values.particleShare = 0.02f + 0.02f * music.intensity + 0.12f * m_shake;
    values.particleLight = 0.35f + 0.6f * music.high + 0.8f * music.lowOnset;
    values.particleSize = 0.0024f;
    values.particlePull = 1.3f;
    values.particleDrift = 0.0004f * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues WarRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void WarRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Every hit shakes the picture, and what shines leaves long trails.
    picture.keep = std::max(picture.keep, 0.9f);
    picture.streakLight += own.streakLight;
    picture.zoom += own.zoom + 0.006f * m_shake;
    picture.colorSplit = std::max(picture.colorSplit, own.colorSplit * 2);
    picture.particleShare = std::max(picture.particleShare, own.particleShare);
}

} // namespace mirrie
