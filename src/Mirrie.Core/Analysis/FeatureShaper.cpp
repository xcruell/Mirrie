#include "Analysis/FeatureShaper.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

// The first bands of the spectrum that belong to the middle and to the high part. See FeatureExtractor.
constexpr size_t FirstMidBand = 8;
constexpr size_t FirstHighBand = 22;

// How much of the way is left after one frame, if a third is left after these seconds.
float Remaining(float seconds) noexcept
{
    return std::exp(-1 / (seconds * FeaturesPerSecond));
}

// 1 at the level, 0 at range decibels below.
float Above(float value, float level, float range) noexcept
{
    return std::clamp(1 + (value - level) / range, 0.0f, 1.0f);
}

void Follow(float& value, float target, float rising, float falling) noexcept
{
    value = std::lerp(target, value, target > value ? rising : falling);
}

} // namespace

void FeatureShaper::StrokeDetector::Follow(float rise, float level, float fading) noexcept
{
    // In decibels, on average over all bands of the part.
    constexpr float LeastRise = 2.5f;
    constexpr float StrongRise = 12;
    constexpr int ShortestDistance = FeaturesPerSecond * 9 / 100;
    constexpr int RisingFrames = 4;

    onset *= fading;
    const bool isStriking = rise > LeastRise + average * 2;
    if (isStriking && framesSince >= ShortestDistance)
    {
        framesSince = 0;
    }
    if (framesSince < RisingFrames)
    {
        onset = std::max(onset, std::clamp(rise / StrongRise, 0.0f, 1.0f) * level);
    }
    ++framesSince;
    average = std::lerp(rise, average, Remaining(0.6f));
}

MusicFeatures FeatureShaper::Shape(const SoundFrame& frame, const SoundLevels& levels) noexcept
{
    constexpr float BandRange = 24;
    constexpr float SpectrumRange = 40;
    const float quick = Remaining(0.012f);
    // Fades in just above the silence, instead of jumping.
    const float presence = std::clamp((frame.loudness - (SoundLevels::Quietest - 12)) / 12, 0.0f, 1.0f);

    std::array<float, SpectrumBands> spectrum{};
    for (size_t band = 0; band < SpectrumBands; ++band)
    {
        spectrum[band] = std::max(frame.spectrum[band] - levels.spectrum[band], -SpectrumRange);
        Follow(m_features.spectrum[band], Above(spectrum[band], 0, SpectrumRange) * presence, quick,
               Remaining(0.12f));
    }
    for (size_t tone = 0; tone < FineTones; ++tone)
    {
        const float place = static_cast<float>(tone) * (SpectrumBands - 1) / (FineTones - 1);
        const size_t lower = std::min(static_cast<size_t>(place), SpectrumBands - 2);
        const float level =
            std::lerp(levels.spectrum[lower], levels.spectrum[lower + 1], place - static_cast<float>(lower));
        const float strength = Above(static_cast<float>(frame.tones[tone]), level, SpectrumRange) * presence;
        m_features.tones[tone] = static_cast<uint8_t>(std::lround(strength * 255));
    }
    Follow(m_features.bass, Above(frame.bands[0], levels.bands[0], BandRange) * presence, quick,
           Remaining(0.22f));
    Follow(m_features.mid, Above(frame.bands[1], levels.bands[1], BandRange) * presence, quick,
           Remaining(0.18f));
    Follow(m_features.high, Above(frame.bands[2], levels.bands[2], BandRange) * presence, quick,
           Remaining(0.12f));
    Follow(m_features.loudness, Above(frame.loudness, levels.loudness, BandRange) * presence, quick,
           Remaining(0.2f));
    Follow(m_features.longLoudness, m_features.loudness, Remaining(3), Remaining(3));

    std::array<float, 3> rises{};
    for (size_t band = 0; band < SpectrumBands && m_previousCount == static_cast<int>(m_previous.size());
         ++band)
    {
        // Three frames earlier, because a stroke needs some time until it fills the window. The louder one of
        // two, so that a tone that only trembles is no stroke.
        const float before = std::max(m_previous[1][band], m_previous[2][band]);
        const size_t part = band < FirstMidBand ? 0 : band < FirstHighBand ? 1 : 2;
        rises[part] += std::max(spectrum[band] - before, 0.0f);
    }
    rises[0] /= FirstMidBand;
    rises[1] /= FirstHighBand - FirstMidBand;
    rises[2] /= SpectrumBands - FirstHighBand;
    m_detectors[0].Follow(rises[0], m_features.bass, Remaining(0.16f));
    m_detectors[1].Follow(rises[1], m_features.mid, Remaining(0.12f));
    m_detectors[2].Follow(rises[2], m_features.high, Remaining(0.07f));
    m_features.lowOnset = m_detectors[0].onset;
    m_features.midOnset = m_detectors[1].onset;
    m_features.highOnset = m_detectors[2].onset;
    m_stroke = (rises[0] * 1.3f + rises[1] + rises[2] * 0.6f) * presence;
    std::ranges::rotate(m_previous, m_previous.end() - 1);
    m_previous[0] = spectrum;
    m_previousCount = std::min(m_previousCount + 1, static_cast<int>(m_previous.size()));

    const float slow = Remaining(0.25f);
    // Without music, the colors stay where they are.
    if (presence > 0)
    {
        m_features.brightness = std::lerp(frame.brightness, m_features.brightness, slow);
        for (size_t pitch = 0; pitch < frame.pitches.size(); ++pitch)
        {
            m_features.pitches[pitch] = std::lerp(frame.pitches[pitch], m_features.pitches[pitch], slow);
        }
    }
    return m_features;
}

float FeatureShaper::Stroke() const noexcept
{
    return m_stroke;
}

} // namespace mirrie
