#include "Styles/SpectrogramRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;

} // namespace

SpectrogramRules::SpectrogramRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_span{m_random}, m_color{m_random}, m_relief{m_random},
      m_turn{m_random}, m_time{m_random.Between(0, 300)}
{
    m_layout = static_cast<size_t>(m_random.Whole(0, 2));
    m_shares[m_layout] = 1;
    m_longestLayout = m_random.Between(18, 34);
}

void SpectrogramRules::ChooseLayout()
{
    m_layout = (m_layout + static_cast<size_t>(m_random.Whole(1, 2))) % m_shares.size();
    m_layoutSeconds = 0;
    m_longestLayout = m_random.Between(18, 34);
}

StageValues SpectrogramRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.45f + 1.1f * trip;
    m_time += StepSeconds;
    m_layoutSeconds += StepSeconds;
    if (m_low.Follow(music.lowOnset) > 0)
    {
        m_pulse = 1;
    }
    m_pulse *= 0.93f;
    if (m_drop.Follow(music.drop) > 0)
    {
        m_palette.Change(m_random);
        ChooseLayout();
    }
    if (m_layoutSeconds > m_longestLayout)
    {
        ChooseLayout();
    }
    for (size_t index = 0; index < m_shares.size(); ++index)
    {
        const float wanted = index == m_layout ? 1.0f : 0.0f;
        m_shares[index] += std::clamp(wanted - m_shares[index], -StepSeconds / 2.5f, StepSeconds / 2.5f);
    }
    m_angle += (m_turn.Step() - 0.5f) * 0.4f * wildness * StepSeconds;

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    // The faster the paper runs, the finer one sees what happens.
    values.source[0] = {m_time, 2.2f + 3.4f * m_span.Step(), m_color.Step(), 0.5f + 0.9f * m_relief.Step()};
    values.source[1] = {m_shares[0], m_shares[1], m_shares[2], m_angle};
    values.source[2] = {0.9f + 0.5f * music.intensity, 0.035f * trip * music.bass, m_pulse, music.highOnset};

    values.keep = 0.5f + 0.25f * trip;
    values.trail = 0.35f + 0.4f * trip;
    values.detail = 0.2f;
    values.glow = 0.5f + 0.2f * music.intensity + 0.3f * music.drop;
    values.glowWidth = 0.5f;
    values.contrast = 1.12f;
    values.saturation = 1.12f;
    values.colorSplit = (0.0008f + 0.003f * music.lowOnset * trip) * wildness;
    values.scanlines = 0.18f;
    values.streakLight = 0.07f + 0.12f * music.drop + 0.06f * music.highOnset;
    values.rayLight = 0.04f + 0.1f * music.buildUp;
    values.particleShare = 0.02f + 0.04f * music.intensity + 0.08f * music.drop;
    values.particleLight = 0.4f + 0.8f * music.highOnset;
    values.particleDrift = 0.0006f * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues SpectrogramRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void SpectrogramRules::AddTo(StageValues& picture, const StageValues& own) const
{
    // Lines of a screen, and light that runs along them.
    picture.scanlines = std::max(picture.scanlines, 0.35f);
    picture.streakLight += own.streakLight + 0.1f;
    picture.contrast = std::max(picture.contrast, 1.15f);
    picture.detail = std::max(picture.detail, 0.4f);
}

} // namespace mirrie
