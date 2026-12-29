#include "Analysis/MusicFeatures.h"

#include <cmath>

namespace mirrie
{

MusicFeatures Mix(const MusicFeatures& from, const MusicFeatures& to, float share) noexcept
{
    MusicFeatures mixed = share < 0.5f ? from : to;
    for (const auto value :
         {&MusicFeatures::bass, &MusicFeatures::mid, &MusicFeatures::high, &MusicFeatures::loudness,
          &MusicFeatures::longLoudness, &MusicFeatures::lowOnset, &MusicFeatures::midOnset,
          &MusicFeatures::highOnset, &MusicFeatures::beatConfidence, &MusicFeatures::brightness,
          &MusicFeatures::intensity, &MusicFeatures::buildUp, &MusicFeatures::drop})
    {
        mixed.*value = std::lerp(from.*value, to.*value, share);
    }
    for (size_t index = 0; index < mixed.pitches.size(); ++index)
    {
        mixed.pitches[index] = std::lerp(from.pitches[index], to.pitches[index], share);
    }
    for (size_t index = 0; index < mixed.spectrum.size(); ++index)
    {
        mixed.spectrum[index] = std::lerp(from.spectrum[index], to.spectrum[index], share);
    }
    for (size_t index = 0; index < mixed.tones.size(); ++index)
    {
        mixed.tones[index] = static_cast<uint8_t>(std::lround(
            std::lerp(static_cast<float>(from.tones[index]), static_cast<float>(to.tones[index]), share)));
    }
    // Two different beats have no middle.
    if (std::abs(to.beat - from.beat) < 1)
    {
        mixed.beat = std::lerp(from.beat, to.beat, static_cast<double>(share));
    }
    return mixed;
}

} // namespace mirrie
