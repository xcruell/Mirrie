#include "Styles/GrowthRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

struct Kind
{
    float feed;
    float kill;
};

// Where the two substances form something that branches and folds: corals, mazes, veins and nets. Those that
// end in single dots look like bacteria.
constexpr std::array<Kind, 6> Kinds{{{0.0545f, 0.062f},
                                     {0.029f, 0.057f},
                                     {0.039f, 0.058f},
                                     {0.026f, 0.053f},
                                     {0.05f, 0.0605f},
                                     {0.034f, 0.0565f}}};

} // namespace

GrowthRules::GrowthRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_zoom{m_random}, m_turn{m_random}, m_variety{m_random},
      m_color{m_random}, m_relief{m_random}, m_grain{m_random}, m_size{m_random}, m_rings{m_random},
      m_time{m_random.Between(0, 500)}, m_seed{m_random.Between(0, 60)}
{
    ChooseKind();
    m_feed = Kinds[m_kind].feed;
    m_kill = Kinds[m_kind].kill;
}

void GrowthRules::ChooseKind()
{
    constexpr int Count = static_cast<int>(Kinds.size());
    // Never the same twice in a row.
    m_kind = (m_kind + static_cast<size_t>(m_random.Whole(1, Count - 1))) % Kinds.size();
    m_kindSeconds = 0;
    m_longestKind = m_random.Between(22, 45);
}

void GrowthRules::SpreadWaves(const MusicFeatures& music, float trip)
{
    for (Wave& wave : m_waves)
    {
        wave.radius += wave.speed * StepSeconds;
        wave.strength *= std::exp(-StepSeconds / 0.5f);
    }
    const auto begin = [&](float x, float y, float speed, float strength) {
        m_waves[m_nextWave] = {x, y, 0.01f, speed, strength};
        m_nextWave = (m_nextWave + 1) % m_waves.size();
    };
    const float stroke = m_low.Follow(music.lowOnset);
    if (stroke > 0)
    {
        m_pulse = 1;
        // Not every stroke, or nothing would ever get the time to grow.
        if (m_random.Share() < 0.12f + 0.2f * trip)
        {
            begin(m_random.Between(-0.8f, 0.8f), m_random.Between(-0.42f, 0.42f), 0.1f + 0.2f * stroke,
                  0.4f * stroke);
        }
    }
    if (m_mid.Follow(music.midOnset) > 0 && m_random.Share() < 0.2f)
    {
        begin(m_random.Between(-0.8f, 0.8f), m_random.Between(-0.42f, 0.42f), 0.08f, 0.35f);
    }
    if (m_drop.Follow(music.drop) > 0)
    {
        ChooseKind();
        m_palette.Change(m_random);
        begin(0, 0, 0.75f, 1);
    }
}

StageValues GrowthRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 1.1f * trip;
    m_time += StepSeconds * (0.4f + 0.8f * music.loudness);
    m_kindSeconds += StepSeconds;
    m_pulse *= 0.93f;
    if (m_kindSeconds > m_longestKind)
    {
        ChooseKind();
    }
    SpreadWaves(music, trip);
    m_feed = std::lerp(m_feed, Kinds[m_kind].feed, 0.006f);
    m_kill = std::lerp(m_kill, Kinds[m_kind].kill, 0.006f);

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_time, m_seed, m_color.Step(), std::min(music.high + music.highOnset, 1.5f)};
    // Slowly toward the reef, faster with the bass.
    const float closer = (0.0004f + 0.0016f * m_zoom.Step() + 0.0022f * music.bass) * wildness;
    const float turn = (m_turn.Step() - 0.5f) * (0.002f + 0.003f * music.mid) * wildness;
    values.source[1] = {closer, turn, (0.0002f + 0.0009f * music.mid) * wildness, 1.0f / RoundsPerStep};
    const float variety = 0.4f + 0.6f * m_variety.Step();
    values.source[2] = {m_feed + 0.002f * music.bass, m_kill, 0.008f * variety, 0.0022f * variety};
    // How much they stretch along the currents, and how large they are.
    const float grain = 1.5f * m_grain.Step() - 0.45f;
    values.source[3] = {0.95f, std::clamp(grain, 0.0f, 0.85f), 1 + 1.3f * m_size.Step(), m_rings.Step()};
    for (size_t index = 0; index < m_waves.size(); ++index)
    {
        const Wave& wave = m_waves[index];
        values.source[4 + index] = {wave.x, wave.y, wave.radius, wave.strength > 0.03f ? wave.strength : 0};
    }
    values.source[8] = {5 + 7 * m_relief.Step() + 2 * m_pulse, 0.5f * m_pulse * music.intensity,
                        std::sin(m_time * 0.05f), std::cos(m_time * 0.037f)};

    values.keep = 0.66f + 0.2f * trip;
    values.detail = 0.25f;
    values.trail = 0.5f + 0.5f * trip;
    values.hueTurn = 0.008f * trip * music.mid;
    values.glow = 0.35f + 0.3f * music.drop + 0.15f * music.intensity;
    values.contrast = 1.18f;
    values.saturation = 1.12f;
    values.colorSplit = (0.001f + 0.005f * music.lowOnset * trip) * wildness;
    values.streakLight = 0.04f + 0.12f * music.drop;
    values.rayLight = 0.04f + 0.2f * music.drop;
    // Plankton.
    values.particleShare = 0.05f + 0.08f * music.intensity + 0.15f * music.drop;
    values.particleLight = 0.5f + 0.6f * music.high + 0.8f * music.highOnset;
    values.particlePull = 1.5f;
    values.particleDrift = (0.0004f + 0.001f * music.mid) * wildness;
    return values;
}

StageValues GrowthRules::Between(const StageValues& values, float) const
{
    // The colony lies between two states that both exist.
    return values;
}

void GrowthRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Sharpened again and again, edges begin to grow by themselves.
    picture.keep = std::max(picture.keep, 0.95f);
    picture.trail = 1;
    picture.detail = 1.1f;
    picture.zoom += own.source[1][0];
    picture.turn += own.source[1][1];
}

} // namespace mirrie
