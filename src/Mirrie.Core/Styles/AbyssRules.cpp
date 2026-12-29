#include "Styles/AbyssRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

AbyssRules::AbyssRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_shafts{m_random}, m_color{m_random},
      m_time{m_random.Between(0, 300)}
{
    for (Jelly& jelly : m_jellies)
    {
        jelly = Arrive(true);
    }
}

AbyssRules::Jelly AbyssRules::Arrive(bool isAnywhere)
{
    Jelly jelly{.size = m_random.Between(0.05f, 0.17f),
                .phase = m_random.Between(0, 1),
                .direction = m_random.Between(-0.7f, 0.7f),
                .pace = m_random.Between(0.8f, 1.25f)};
    // Small ones are far away, and swim up from below.
    jelly.x = m_random.Between(-0.85f, 0.85f);
    jelly.y = isAnywhere ? m_random.Between(-0.45f, 0.6f) : 0.55f + jelly.size * 1.2f;
    return jelly;
}

void AbyssRules::Swim(const MusicFeatures& music, float wildness)
{
    const bool isStriking = m_low.Follow(music.lowOnset) > 0;
    const bool isFlashing = m_mid.Follow(music.midOnset) > 0;
    for (size_t index = 0; index < m_jellies.size(); ++index)
    {
        Jelly& jelly = m_jellies[index];
        const float before = jelly.phase;
        jelly.phase += (0.16f + 0.3f * music.bass) * jelly.pace * wildness * StepSeconds;
        // Half of them pull themselves together with the beat.
        if (isStriking && index % 2 == 0 && std::fmod(jelly.phase, 1.0f) > 0.45f)
        {
            jelly.phase = std::ceil(jelly.phase);
        }
        if (std::floor(jelly.phase) != std::floor(before))
        {
            jelly.speed += 0.09f * wildness;
            jelly.glow = std::min(jelly.glow + 0.5f, 1.3f);
        }
        if (isFlashing && m_random.Share() < 0.3f)
        {
            jelly.glow = std::min(jelly.glow + 0.4f, 1.3f);
        }
        jelly.speed *= std::exp(-StepSeconds / 0.9f);
        jelly.glow = std::lerp(jelly.glow, 0.3f + 0.35f * music.loudness, 0.02f);
        jelly.direction = std::clamp(
            jelly.direction + 0.25f * std::sin(m_time * 0.3f + static_cast<float>(index) * 2) * StepSeconds,
            -1.1f, 1.1f);
        const float way = (0.012f + jelly.speed) * (0.5f + 4 * jelly.size) * StepSeconds;
        jelly.x += std::sin(jelly.direction) * way;
        jelly.y -= std::cos(jelly.direction) * way;
        if (jelly.y < -0.6f - 3.2f * jelly.size || std::abs(jelly.x) > 1.15f + jelly.size)
        {
            jelly = Arrive(false);
        }
    }
}

StageValues AbyssRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 0.9f * trip;
    m_time += StepSeconds * (0.5f + 0.6f * music.loudness);
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
    }
    Swim(music, wildness);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, 0.3f + 0.7f * m_shafts.Step(), m_color.Step(),
                        0.5f + 0.6f * music.longLoudness};
    for (size_t index = 0; index < m_jellies.size(); ++index)
    {
        const Jelly& jelly = m_jellies[index];
        values.source[1 + index] = {jelly.x, jelly.y, jelly.size, jelly.phase};
        values.source[7 + index / 4][index % 4] = jelly.direction;
        if (index < 4)
        {
            values.source[9][index] = jelly.glow;
        }
        else
        {
            values.source[8][index - 2] = jelly.glow;
        }
    }

    values.keep = 0.86f + 0.07f * trip;
    values.trail = 0.75f;
    values.detail = 0.15f;
    // Everything hangs in the same slow water.
    values.flow = (0.0006f + 0.0012f * music.mid) * wildness;
    values.flowScale = 1.8f;
    values.hueTurn = 0.004f * trip * music.mid;
    values.glow = 0.65f + 0.2f * music.intensity + 0.3f * music.drop;
    values.glowWidth = 0.66f;
    values.contrast = 1.12f;
    values.saturation = 1.15f;
    values.colorSplit = 0.0008f + 0.002f * music.drop * trip;
    values.rayLight = 0.05f + 0.1f * music.buildUp;
    values.streakLight = 0.02f;
    // Marine snow.
    values.particleShare = 0.1f + 0.08f * music.intensity + 0.2f * music.drop;
    values.particleLight = 0.35f + 0.7f * music.high + music.highOnset;
    values.particleSize = 0.0015f;
    values.particleDrift = (0.0005f + 0.0008f * music.mid) * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues AbyssRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void AbyssRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // The picture hangs in water.
    picture.keep = std::max(picture.keep, 0.94f);
    picture.trail = 1;
    picture.flow += own.flow * 2.5f;
    picture.flowScale = own.flowScale;
    picture.glow = std::max(picture.glow, own.glow);
    picture.particleShare = std::max(picture.particleShare, own.particleShare);
}

} // namespace mirrie
