#pragma once

#include <array>
#include <cstdint>

namespace mirrie
{

// Every second has this many of them, no matter which file or device the sound comes from.
inline constexpr int FeaturesPerSecond = 100;
inline constexpr size_t SpectrumBands = 32;
inline constexpr size_t FineTones = 128;

enum class Course : int32_t
{
    Calm,
    BuildUp,
    Climax,
    Fall,
};

// What the pictures know about the music at one moment. The only thing that passes between sound and picture.
//
// Everything goes from 0 to 1 unless it says otherwise, and does not depend on how loud the song is.
struct MusicFeatures
{
    float bass{};
    float mid{};
    float high{};
    float loudness{};
    // Over several seconds.
    float longLoudness{};
    // Jump up when something strikes and fade again: roughly kick, snare and hi-hat.
    float lowOnset{};
    float midOnset{};
    float highOnset{};
    // Beats a minute. 0 as long as there is none.
    float tempo{};
    // How sure the beat is. Below about 0.4, only the onsets are worth following.
    float beatConfidence{};
    // Beats since the start of the song. The digits after the point are the place within the beat, and every
    // fourth one starts a bar.
    double beat{};
    // From dark to bright timbre.
    float brightness{};
    // Where the song stands between its quietest and its strongest part.
    float intensity{};
    // Rises until the drop.
    float buildUp{};
    // Jumps up at a drop and fades within a few seconds.
    float drop{};
    // -1 if none is known, which is always the case without the whole song.
    float secondsToDrop{-1};
    Course course{Course::Calm};
    int32_t unused{};
    // From C to B. The strongest is 1.
    std::array<float, 12> pitches{};
    // From low to high, in steps that sound equal.
    std::array<float, SpectrumBands> spectrum{};
    // The same range in finer steps and without smoothing, from 0 to 255. Small, because long songs have
    // many.
    std::array<uint8_t, FineTones> tones{};
};

// For the moment between two others, and to pass smoothly from one source to another one.
[[nodiscard]] MusicFeatures Mix(const MusicFeatures& from, const MusicFeatures& to, float share) noexcept;

} // namespace mirrie
