#include "Styles/WormholeRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// How far one can see. The next section stays hidden behind it until it matters.
constexpr float Sight = 34;
// Of the shocks, for each second.
constexpr float ShockSpeed = 26;
constexpr int Materials = 4;

} // namespace

WormholeRules::WormholeRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_section{ChooseSection()}, m_nextSection{ChooseSection()},
      m_border{m_random.Between(60, 110)}, m_travel{0}, m_bendPhase{m_random.Between(0, 100)},
      m_time{m_random.Between(0, 500)}
{
    m_rollDirection = m_random.Share() < 0.5f ? -1.0f : 1.0f;
}

WormholeRules::Section WormholeRules::ChooseSection()
{
    return {.folds = static_cast<float>(m_random.Whole(2, 7)),
            .foldDepth = m_random.Between(0.05f, 0.34f),
            .twist = m_random.Between(0.05f, 0.4f) * (m_random.Share() < 0.5f ? -1.0f : 1.0f),
            .ribs = m_random.Share() < 0.45f ? m_random.Between(0.05f, 0.16f) : 0.0f,
            .patternScale = m_random.Between(0.7f, 1.6f),
            .patternWarp = m_random.Between(0.5f, 2.2f),
            .color = m_random.Share(),
            .veins = m_random.Between(0.35f, 1),
            // Rarely the same as before.
            .material =
                static_cast<float>(m_material = (m_material + m_random.Whole(1, Materials - 1)) % Materials),
            .corners = m_random.Share() < 0.4f ? m_random.Between(0.4f, 1) : 0.0f};
}

void WormholeRules::MoveBorder(const MusicFeatures& music, float speed)
{
    const bool isDropping = music.drop > m_lastDrop + 0.3f;
    m_lastDrop = music.drop;
    // The last seconds before a drop, its tunnel already comes into sight.
    const float arrival = m_travel + music.secondsToDrop * speed;
    if (music.secondsToDrop > 0 && arrival - m_travel > Sight)
    {
        m_border = std::max(m_border, arrival);
    }
    if (isDropping)
    {
        // If the drop came as a surprise, the new tunnel comes toward the viewer.
        m_border = std::min(m_border, m_travel + 5);
        m_opening = 1;
        m_palette.Change(m_random);
    }
    if (m_travel > m_border + 2)
    {
        m_section = m_nextSection;
        m_nextSection = ChooseSection();
        m_border = m_travel + m_random.Between(70, 150);
        if (m_opening < 0.2f)
        {
            m_palette.Change(m_random);
        }
    }
}

void WormholeRules::SendShocks(const MusicFeatures& music)
{
    for (Shock& shock : m_shocks)
    {
        shock.distance += ShockSpeed * StepSeconds;
        shock.strength *= 0.975f;
    }
    if (music.lowOnset > m_lastOnset + 0.15f)
    {
        m_shocks[m_nextShock] = {.distance = 0, .strength = music.lowOnset};
        m_nextShock = (m_nextShock + 1) % m_shocks.size();
    }
    m_lastOnset = music.lowOnset;
}

StageValues WormholeRules::Step(const MusicFeatures& music, float trip)
{
    m_time += StepSeconds;
    const float wildness = 0.45f + trip * 1.1f;
    const float before = m_travel;
    const float rollBefore = m_roll;

    float speed = (1.3f + 3 * music.intensity * music.longLoudness + 1.6f * music.bass) * wildness;
    // Breathes in before the drop, then shoots forward.
    speed *= 1 - 0.55f * music.buildUp * music.buildUp;
    speed += 9 * music.drop * music.drop * wildness;
    MoveBorder(music, std::max(speed, 0.5f));
    const float toBorder = m_border - m_travel;
    if (music.secondsToDrop > 0.05f && toBorder > 0 && toBorder < Sight * 1.3f && music.secondsToDrop < 12)
    {
        // Arrives exactly in time.
        speed = std::lerp(speed, toBorder / music.secondsToDrop, 0.7f);
    }
    m_speed = std::lerp(m_speed, speed, 0.06f);
    m_travel += m_speed * StepSeconds;

    const float turning = (0.05f + 0.22f * music.mid + 0.5f * music.buildUp * music.buildUp) *
                          m_rollDirection * wildness * std::cos(m_time * 0.07f);
    m_rollSpeed =
        std::lerp(m_rollSpeed, turning + music.midOnset * 0.25f * m_rollDirection * wildness, 0.05f);
    m_roll += m_rollSpeed * StepSeconds;
    m_bend = std::lerp(m_bend, 0.8f + 1.1f * music.intensity + 0.7f * trip, 0.004f);
    m_opening = std::max(m_opening - StepSeconds / 2.5f, 0.0f);
    SendShocks(music);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    const auto describe = [&](size_t place, const Section& section) {
        values.source[place] = {section.folds, section.foldDepth, section.twist, section.ribs};
        values.source[place + 1] = {section.patternScale, section.patternWarp * (0.7f + 0.6f * trip),
                                    section.color, section.veins};
    };
    values.source[0] = {m_travel, before, m_roll, rollBefore};
    values.source[1] = {m_bend, m_bendPhase, 1 + 0.32f * music.bass * wildness - 0.25f * music.buildUp,
                        m_opening};
    describe(2, m_section);
    describe(4, m_nextSection);
    values.source[6] = {m_border, m_time, music.highOnset, music.buildUp};
    values.source[9] = {m_section.material, m_section.corners, m_nextSection.material, m_nextSection.corners};
    for (size_t index = 0; index < m_shocks.size(); ++index)
    {
        values.source[7][index] = m_shocks[index].distance;
        values.source[8][index] = m_shocks[index].strength;
    }

    // Enough of the old picture stays that light leaves trails, and more of it in the loud parts.
    values.keep = std::min(0.8f + 0.1f * trip + 0.06f * music.intensity, 0.96f);
    values.swirl = (0.002f + 0.012f * music.drop) * m_rollDirection * wildness;
    values.flow = (0.0006f + 0.0022f * music.bass) * wildness;
    values.flowScale = 2.5f;
    values.zoom = 0.004f * music.lowOnset * wildness;
    values.hueTurn = 0.012f * trip * music.mid;
    values.detail = 0.25f;
    values.trail = 0.15f + 0.2f * trip;
    values.glow = 0.45f + 0.3f * music.drop + 0.15f * music.intensity;
    values.contrast = 1.18f;
    values.saturation = 1.12f;
    values.colorSplit = (0.001f + 0.005f * music.lowOnset * trip + 0.008f * music.drop) * wildness;
    values.glowWidth = 0.66f;
    // The light at the end shines through the dust, most of all right before the drop.
    values.rayLight = 0.12f + 0.4f * music.buildUp + 0.25f * music.drop + 0.08f * music.lowOnset;
    values.streakLight = 0.05f + 0.16f * music.drop + 0.05f * music.highOnset;
    values.particleShare = 0.08f + 0.12f * music.intensity + 0.2f * music.drop + 0.12f * music.buildUp;
    values.particleLight = 0.8f + 0.8f * music.high + 1.6f * music.highOnset + 0.8f * music.drop;
    values.particlePull = 1;
    values.particleDrift = (0.0002f + 0.0008f * music.mid) * wildness;
    return values;
}

StageValues WormholeRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    const auto [travel, travelBefore, roll, rollBefore] = values.source[0];
    between.source[0] = {std::lerp(travelBefore, travel, share), travelBefore,
                         std::lerp(rollBefore, roll, share), rollBefore};
    const float missing = (1 - share) * StepSeconds;
    between.source[6][1] -= missing;
    for (float& distance : between.source[7])
    {
        distance -= ShockSpeed * missing;
    }
    return between;
}

void WormholeRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Everything is pulled past the viewer.
    picture.keep = std::max(picture.keep, 0.92f);
    picture.trail = 1;
    picture.zoom += 0.004f + 0.0016f * m_speed;
    picture.swirl += own.swirl * 2;
    picture.rayLight += own.rayLight;
    picture.particlePull = std::max(picture.particlePull, own.particlePull);
}

} // namespace mirrie
