#include "Styles/LiquidCrystalRules.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr float StepSeconds = 1.0f / StepsPerSecond;
constexpr float ShortestShot = 3.5f;
constexpr float SmallestView = 0.55f;
constexpr float LargestView = 1.5f;

} // namespace

LiquidCrystalRules::LiquidCrystalRules(uint64_t seed)
    : m_random{seed}, m_palette{m_random}, m_shot{ChooseShot()}
{
    m_longestShot = m_random.Between(9, 18);
    m_time = m_random.Between(0, 500);
}

LiquidCrystalRules::Shot LiquidCrystalRules::ChooseShot()
{
    const float direction = m_random.Between(0, 6.283f);
    const float pan = m_random.Between(0.08f, 0.35f);
    return {.seed = m_random.Between(0, 60),
            .scale = m_random.Between(0.7f, 1.9f),
            .warp = m_random.Between(0.5f, 1.5f),
            .panX = std::cos(direction) * pan,
            .panY = std::sin(direction) * pan,
            .zoom = m_random.Between(-0.3f, 0.45f),
            .turn = m_random.Between(-0.35f, 0.35f),
            .folding = m_random.Share()};
}

bool LiquidCrystalRules::IsTimeToCut(const MusicFeatures& music) noexcept
{
    const bool isDropping = music.drop > m_lastDrop + 0.3f;
    const bool isStriking = music.lowOnset > m_lastOnset + 0.25f;
    m_lastDrop = music.drop;
    m_lastOnset = music.lowOnset;
    // The more is going on, the sooner. Without a stroke to cut on, at some point anyway.
    const float wanted = std::lerp(m_longestShot, ShortestShot, music.intensity * 0.8f);
    return isDropping || (isStriking && m_shotSeconds > wanted) || m_shotSeconds > m_longestShot * 1.5f;
}

StageValues LiquidCrystalRules::Step(const MusicFeatures& music, float trip)
{
    const float timePassed = StepSeconds * (0.35f + 0.9f * music.loudness);
    m_time += timePassed;
    m_shotSeconds += StepSeconds;
    const float wildness = 0.4f + trip * 1.2f;
    if (IsTimeToCut(music))
    {
        m_shot = ChooseShot();
        m_shotSeconds = 0;
        m_longestShot = m_random.Between(9, 18);
        m_damage = 1;
        m_size = 1;
        m_zoom = m_shot.zoom;
        m_angle = m_random.Between(-0.6f, 0.6f);
        if (music.drop > 0.5f || m_random.Share() < 0.4f)
        {
            m_palette.Change(m_random);
        }
    }
    m_damage *= std::exp(-StepSeconds / (0.7f + 1.6f * trip));
    m_pulse = std::max(m_pulse * 0.9f, music.lowOnset);

    const float pace =
        (0.3f + 0.6f * music.loudness + 0.6f * m_pulse + 0.4f * music.drop) * wildness * StepSeconds;
    const float panX = m_shot.panX * pace;
    const float panY = m_shot.panY * pace;
    // Swings back before the shapes get lost in the distance or too large to recognize.
    if ((m_size < SmallestView && m_shot.zoom > 0) || (m_size > LargestView && m_shot.zoom < 0))
    {
        m_shot.zoom = -m_shot.zoom;
    }
    m_zoom = std::lerp(m_zoom, m_shot.zoom, 0.04f);
    const float zoom = m_zoom * pace;
    const float turn = m_shot.turn * pace;
    m_panX += panX * m_size;
    m_panY += panY * m_size;
    m_size *= 1 - zoom;
    m_angle += turn;

    StageValues values;
    values.palette = m_palette.Step(music.brightness);
    values.source[0] = {m_panX, m_panY, m_size, m_angle};
    values.source[1] = {panX, panY, zoom, turn};
    values.source[2] = {m_shot.seed, m_shot.scale, m_shot.warp * (0.8f + 0.5f * music.bass), m_shot.folding};
    values.source[3] = {m_time, m_pulse, music.high, music.highOnset};
    // How far the shapes themselves flow in one step, and how much of their time passes.
    values.source[4] = {(0.0008f + 0.002f * music.mid + 0.002f * m_pulse) * wildness, timePassed, 0, 0};

    const float wound =
        std::min(m_damage + 0.55f * music.buildUp * trip + 0.35f * music.midOnset * trip, 1.0f);
    values.tearShare = std::clamp(0.1f * trip + 0.8f * wound, 0.0f, 0.85f);
    values.tearSize = std::lerp(0.22f, 0.42f, wound);
    values.tearForce = 1.5f + (1.4f * m_pulse + 1.6f * m_damage) * wildness;
    values.tearRepair = 0.012f + 0.06f * music.midOnset * (1 - m_damage) + 0.02f * (1 - trip);
    values.keep = 0.83f;
    values.detail = 0.35f;
    values.flow = 0.0012f * music.bass * wildness;
    values.flowScale = 3;
    values.hueTurn = 0.02f * m_damage * trip;
    values.glow = 0.35f + 0.4f * music.drop;
    values.colorSplit = (0.001f + 0.006f * m_damage * trip + 0.004f * music.highOnset) * wildness;
    values.streakLight = 0.06f + 0.35f * music.drop + 0.1f * music.highOnset;
    // Splashes of paint that come loose with the strokes.
    values.particleShare = 0.03f + 0.06f * music.intensity + 0.14f * m_damage;
    values.particleSize = 0.0019f;
    values.particleLight = 0.4f + 0.5f * music.high + 0.9f * m_pulse;
    values.particlePull = 1.6f;
    values.particleDrift = (0.0006f + 0.0025f * m_pulse) * wildness;
    return values;
}

StageValues LiquidCrystalRules::Between(const StageValues& values, float share) const
{
    StageValues between = values;
    const float missing = 1 - share;
    const auto [panX, panY, zoom, turn] = values.source[1];
    const float sizeBefore = values.source[0][2] / (1 - zoom);
    between.source[0] = {values.source[0][0] - panX * sizeBefore * missing,
                         values.source[0][1] - panY * sizeBefore * missing, sizeBefore * (1 - zoom * share),
                         values.source[0][3] - turn * missing};
    between.source[1] = {panX * share, panY * share, zoom * share, turn * share};
    between.source[3][0] -= values.source[4][1] * missing;
    between.source[4][0] *= share;
    return between;
}

void LiquidCrystalRules::AddTo(StageValues& picture, const StageValues& own) const
{
    picture.tearSize = own.tearSize;
    picture.tearShare = own.tearShare;
    // Other styles move in jolts. Carried on with full force, they would leave copies of every edge behind.
    picture.tearForce = own.tearForce * 0.35f;
    picture.tearRepair = own.tearRepair;
    picture.colorSplit = std::max(picture.colorSplit, own.colorSplit);
    picture.hueTurn += own.hueTurn;
}

} // namespace mirrie
