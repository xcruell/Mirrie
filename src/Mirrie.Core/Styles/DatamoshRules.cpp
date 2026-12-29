#include "Styles/DatamoshRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
// Of the images, so that the edges stay outside while the camera moves.
constexpr float LargestView = 0.92f;
constexpr float SmallestView = 0.55f;

} // namespace

DatamoshRules::DatamoshRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_shot{ChooseShot()},
      m_image{static_cast<float>(m_random.Whole(0, 5000))}, m_longestShot{m_random.Between(7, 13)},
      m_size{0.8f}, m_time{m_random.Between(0, 300)}, m_grid{m_random.Between(0.018f, 0.034f)}
{
}

DatamoshRules::Shot DatamoshRules::ChooseShot()
{
    const float direction = m_random.Between(0, 6.283f);
    const float pan = m_random.Between(0.04f, 0.16f);
    return {.panX = std::cos(direction) * pan,
            .panY = std::sin(direction) * pan,
            .zoom = m_random.Between(0.05f, 0.22f) * (m_random.Share() < 0.5f ? -1.0f : 1.0f),
            .turn = m_random.Between(-0.12f, 0.12f),
            .bend = m_random.Between(0.0008f, 0.0035f)};
}

void DatamoshRules::Cut()
{
    m_shot = ChooseShot();
    m_image += static_cast<float>(m_random.Whole(1, 7));
    m_size = m_random.Between(0.62f, 0.85f);
    m_x = 0;
    m_y = 0;
    m_mosh = 1;
    m_push = 1;
    m_shotSeconds = 0;
    m_longestShot = m_random.Between(7, 13);
    m_grid = m_random.Between(0.018f, 0.034f);
    m_palette.Change(m_random);
}

StageValues DatamoshRules::Step(const MusicFeatures& music, float trip)
{
    const float wildness = 0.4f + 1.2f * trip;
    m_time += StepSeconds * (0.4f + 0.8f * music.loudness);
    m_shotSeconds += StepSeconds;
    const float stroke = m_low.Follow(music.lowOnset);
    if (stroke > 0)
    {
        m_push = std::max(m_push, stroke);
    }
    m_push *= 0.93f;
    const bool isDropping = m_drop.Follow(music.drop) > 0;
    const float wanted = std::lerp(m_longestShot, 4.5f, 0.8f * music.intensity);
    if (isDropping || (stroke > 0 && m_shotSeconds > wanted) || m_shotSeconds > m_longestShot * 1.5f)
    {
        Cut();
    }
    if (m_mid.Follow(music.midOnset) > 0 && m_random.Share() < 0.3f + 0.4f * trip)
    {
        // The movement alone returns for a moment, also within a shot.
        m_mosh = std::max(m_mosh, 0.65f + 0.3f * trip);
    }
    m_mosh = std::max(m_mosh - StepSeconds / (3 + 5 * trip), 0.0f);

    const float pace =
        (0.25f + 0.5f * music.loudness + 1.1f * m_push + 0.6f * music.drop) * wildness * StepSeconds;
    if ((m_size < SmallestView && m_shot.zoom > 0) || (m_size > LargestView && m_shot.zoom < 0))
    {
        m_shot.zoom = -m_shot.zoom;
    }
    const float room = (1 - m_size) / 2;
    if (std::abs(m_x) > room)
    {
        m_shot.panX = -std::copysign(m_shot.panX, m_x);
    }
    if (std::abs(m_y) > room)
    {
        m_shot.panY = -std::copysign(m_shot.panY, m_y);
    }
    const float panX = m_shot.panX * pace;
    const float panY = m_shot.panY * pace;
    const float zoom = m_shot.zoom * pace;
    m_x += panX * m_size;
    m_y += panY * m_size;
    m_size *= 1 - zoom;

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_image, m_time, m_mosh, m_grid};
    values.source[1] = {m_x, m_y, m_size, m_shot.bend * (0.4f + 0.8f * m_push) * wildness};
    // The movement of one step, and how much stronger it is while it drags the old image along.
    values.source[2] = {panX, panY, zoom, m_shot.turn * pace};
    values.source[3] = {1 + 2.2f * m_mosh, 0.6f + 0.6f * music.intensity, music.highOnset, m_push};

    values.keep = 0.8f;
    values.trail = 1;
    values.detail = 0.3f;
    values.hueTurn = 0.012f * m_mosh * trip;
    values.glow = 0.25f + 0.3f * music.drop;
    values.contrast = 1.08f;
    values.saturation = 1.12f;
    values.colorSplit = (0.0008f + 0.005f * m_mosh * m_push) * wildness;
    values.streakLight = 0.03f + 0.15f * music.drop;
    values.rayLight = 0.02f + 0.05f * music.buildUp;
    values.particleShare = 0.01f + 0.05f * m_mosh;
    values.particleLight = 0.4f + 0.5f * music.high + 0.5f * m_push;
    values.particlePull = 1.6f;
    values.particleDrift = 0.0006f * wildness;
    m_before = m_now;
    m_now = values.source;
    return values;
}

StageValues DatamoshRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    between.source = MixSource(m_before, values.source, share);
    return between;
}

void DatamoshRules::AddTo(StageValues& picture, const StageValues&) const
{
    // Pieces of the picture hang and follow a movement that no longer belongs to them.
    picture.tearShare = std::max(picture.tearShare, 0.5f * m_mosh);
    picture.tearSize = 0.3f;
    picture.tearForce = 0.5f + 0.6f * m_push;
    picture.tearRepair = 0.03f;
    picture.keep = std::max(picture.keep, 0.88f);
}

} // namespace mirrie
