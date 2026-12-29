#pragma once

#include <array>
#include <cstdint>

#include "Analysis/FeatureExtractor.h"
#include "Analysis/MusicFeatures.h"

namespace mirrie
{

// What counts as loud in a song, in decibels. Makes quiet and loud songs move the picture equally.
struct SoundLevels
{
    // Nothing below this counts as music, so that silence stays calm and noise is not blown up.
    static constexpr float Quietest = -50;
    // Bass, middle and high tones may be so much quieter than the whole. If they are even quieter, the song
    // hardly has any.
    static constexpr std::array<float, 3> QuietestBands{15, 20, 30};
    static constexpr float QuietestSpectrum = 40;

    float loudness{Quietest};
    std::array<float, 3> bands{Quietest, Quietest, Quietest};
    std::array<float, SpectrumBands> spectrum{};
};

// Turns measurements into features: relative to the levels, quick to rise and slow to fall, with the strokes
// in them. Leaves out the beat and the course, which need more than the present.
class FeatureShaper
{
public:
    [[nodiscard]] MusicFeatures Shape(const SoundFrame& frame, const SoundLevels& levels) noexcept;

    // How strongly anything struck in the last frame. For FindBeats.
    [[nodiscard]] float Stroke() const noexcept;

private:
    // Notices when something strikes in one part of the spectrum.
    struct StrokeDetector
    {
        float average{};
        float onset{};
        int framesSince{1000};

        void Follow(float rise, float level, float fading) noexcept;
    };

    MusicFeatures m_features;
    // The spectra before this one, the newest first.
    std::array<std::array<float, SpectrumBands>, 3> m_previous{};
    int m_previousCount{};
    std::array<StrokeDetector, 3> m_detectors;
    float m_stroke{};
};

} // namespace mirrie
