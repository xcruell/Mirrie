#include "Analysis/LiveFeatures.h"

#include <algorithm>
#include <cmath>

#include "Analysis/BeatTracker.h"

namespace mirrie
{

namespace
{

constexpr size_t RememberedStrokes = FeaturesPerSecond * 10;
constexpr int64_t FramesBetweenSearches = FeaturesPerSecond / 2;

// Decibels, which rise quickly to something louder and forget it slowly.
void FollowLevel(float& level, float value, float least) noexcept
{
    constexpr float Rising = 0.06f;
    constexpr float FallingPerFrame = 0.5f / FeaturesPerSecond;
    level = value > level ? std::lerp(level, value, Rising) : level - FallingPerFrame;
    level = std::max(level, least);
}

} // namespace

MusicFeatures LiveFeatures::Next(const SoundFrame& frame)
{
    FollowLevels(frame);
    MusicFeatures features = m_shaper.Shape(frame, m_levels);
    if (m_strokes.size() == RememberedStrokes)
    {
        m_strokes.erase(m_strokes.begin(), m_strokes.begin() + FramesBetweenSearches);
    }
    m_strokes.push_back(m_shaper.Stroke());
    ++m_frames;
    FollowBeat(features);
    FollowCourse(frame, features);
    return features;
}

void LiveFeatures::FollowLevels(const SoundFrame& frame) noexcept
{
    if (!m_hasLevels && frame.loudness > SoundLevels::Quietest)
    {
        // Otherwise the first second would be much too strong.
        m_levels.loudness = frame.loudness;
        m_levels.bands = frame.bands;
        m_levels.spectrum = frame.spectrum;
        m_hasLevels = true;
    }
    FollowLevel(m_levels.loudness, frame.loudness, SoundLevels::Quietest);
    for (size_t band = 0; band < frame.bands.size(); ++band)
    {
        FollowLevel(m_levels.bands[band], frame.bands[band],
                    m_levels.loudness - SoundLevels::QuietestBands[band]);
    }
    for (size_t band = 0; band < SpectrumBands; ++band)
    {
        FollowLevel(m_levels.spectrum[band], frame.spectrum[band],
                    m_levels.loudness - SoundLevels::QuietestSpectrum);
    }
}

void LiveFeatures::FollowBeat(MusicFeatures& features)
{
    const double step = m_tempo / 60.0 / FeaturesPerSecond;
    // Catches up or waits a little, so that the beat never jumps or goes back.
    const double correction = std::clamp(m_beatError * 0.03, -step * 0.7, 0.05);
    m_beat += step + correction;
    m_beatError -= correction;
    if (m_frames % FramesBetweenSearches == 0)
    {
        const BeatGrid grid = FindBeats(m_strokes, m_tempo > 0 ? m_tempo : 120.0f);
        m_confidence = std::lerp(m_confidence, grid.confidence, 0.4f);
        if (!grid.beats.empty() && grid.confidence > 0.2f)
        {
            const double since = static_cast<double>(m_strokes.size() - 1) - grid.beats.back();
            const double phase = since * grid.tempo / 60.0 / FeaturesPerSecond;
            const double difference = phase - m_beat;
            m_beatError = difference - std::round(difference);
            m_tempo = grid.tempo;
        }
    }
    features.tempo = m_tempo;
    features.beatConfidence = m_confidence;
    features.beat = m_beat;
}

void LiveFeatures::FollowCourse(const SoundFrame& frame, MusicFeatures& features) noexcept
{
    // In decibels.
    constexpr float DropContrast = 6;
    constexpr int ShortestDistance = FeaturesPerSecond * 8;
    // Not the features: after a quiet start, those already count the quiet part as loud.
    const float power =
        (std::max(frame.loudness, SoundLevels::Quietest) + std::max(frame.bands[0], SoundLevels::Quietest)) /
        2;
    m_presentPower = std::lerp(m_presentPower, power, 1.0f / (FeaturesPerSecond * 0.25f));
    m_usualPower = std::lerp(m_usualPower, power, 1.0f / (FeaturesPerSecond * 4));
    ++m_framesSinceDrop;
    m_drop *= std::exp(-1.0f / (FeaturesPerSecond * 1.5f));
    if (m_presentPower - m_usualPower > DropContrast && m_framesSinceDrop > ShortestDistance)
    {
        m_drop = 1;
        m_framesSinceDrop = 0;
    }
    const float activity = std::max({features.lowOnset, features.midOnset, features.highOnset});
    const float strength = features.loudness * 0.4f + features.bass * 0.35f + activity * 0.5f;
    m_intensity = std::lerp(m_intensity, std::min(strength, 1.0f), 1.0f / (FeaturesPerSecond * 1.5f));
    m_earlierIntensity = std::lerp(m_earlierIntensity, m_intensity, 1.0f / (FeaturesPerSecond * 5));
    const float change = m_intensity - m_earlierIntensity;
    features.drop = m_drop;
    features.intensity = m_intensity;
    features.buildUp = std::clamp(change * 3, 0.0f, 0.6f);
    features.course = m_intensity > 0.65f ? Course::Climax
                      : change > 0.08f    ? Course::BuildUp
                      : change < -0.08f   ? Course::Fall
                                          : Course::Calm;
}

} // namespace mirrie
