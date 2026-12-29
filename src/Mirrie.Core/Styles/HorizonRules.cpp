#include "Styles/HorizonRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

HorizonRules::HorizonRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_height{m_random}, m_distance{m_random}, m_roll{m_random},
      m_width{m_random}, m_color{m_random}, m_time{m_random.Between(0, 400)},
      m_orbit{m_random.Between(0, 6.283f)}
{
    m_turnSide = m_random.Share() < 0.5f ? -1.0f : 1.0f;
}

StageValues HorizonRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.4f + 1.2f * trip;
    m_time += StepSeconds * (0.5f + 0.8f * music.loudness + 1.2f * music.drop) * wildness;
    if (const float stroke = m_low.Follow(music.lowOnset); stroke > 0)
    {
        m_pulse = std::max(m_pulse, stroke);
        m_flares[m_nextFlare] = {m_random.Between(0, 6.283f), stroke};
        m_nextFlare = (m_nextFlare + 1) % m_flares.size();
    }
    m_pulse *= 0.94f;
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
    }
    m_jet = std::lerp(m_jet, std::min(1.4f * music.drop + 0.5f * music.buildUp * music.buildUp, 1.0f), 0.03f);
    m_orbit += (0.03f + 0.05f * music.mid + 0.12f * music.drop) * m_turnSide * wildness * StepSeconds;
    // Mostly seen from the side, where the light of the far half bends over the hole.
    const float height = 0.06f + 0.55f * m_height.Step();
    m_tilt = std::lerp(m_tilt, height, 0.004f);
    const float away = 9 + 7 * m_distance.Step() - 2.5f * music.buildUp - 1.5f * music.drop;
    m_away = std::lerp(m_away, away, 0.008f);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_orbit, m_tilt, m_away};
    values.source[1] = m_now[0];
    values.source[2] = {2.4f, 7 + 4 * m_width.Step(), 0.5f * (m_roll.Step() - 0.5f) * 1.6f, 0.4f * m_pulse};
    values.source[3] = {m_jet, 0.55f, 0.7f + 0.6f * music.intensity, m_color.Step()};
    for (size_t index = 0; index < m_flares.size(); ++index)
    {
        Flare& flare = m_flares[index];
        flare.strength *= 0.985f;
        flare.place += 0.9f * wildness * StepSeconds;
        values.source[4][index] = flare.place;
        values.source[5][index] = flare.strength;
    }

    values.keep = 0.72f + 0.15f * trip;
    values.trail = 0.3f + 0.3f * trip;
    values.detail = 0.15f;
    values.swirl = (0.001f + 0.006f * music.drop) * m_turnSide * wildness;
    values.glow = 0.5f + 0.25f * music.intensity + 0.3f * music.drop;
    values.glowWidth = 0.66f;
    values.contrast = 1.15f;
    values.saturation = 1.1f;
    values.colorSplit = (0.0008f + 0.004f * music.drop + 0.002f * music.lowOnset * trip) * wildness;
    values.streakLight = 0.12f + 0.2f * music.drop + 0.06f * m_pulse;
    values.rayLight = 0.05f + 0.15f * music.buildUp;
    values.particleShare = 0.015f + 0.015f * music.intensity + 0.05f * music.drop;
    values.particleLight = 0.5f + 0.8f * music.high + music.highOnset;
    values.particleDrift = 0.0004f * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues HorizonRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void HorizonRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Everything falls toward the middle and turns faster there.
    picture.keep = std::max(picture.keep, 0.93f);
    picture.trail = std::max(picture.trail, 0.85f);
    picture.zoom -= 0.0035f;
    picture.swirl += own.swirl * 3 + 0.012f * m_turnSide;
    picture.streakLight += own.streakLight;
}

} // namespace mirrie
