#pragma once

#include <deque>
#include <optional>

#include "AudioDecoder.h"

namespace mirrie
{

// From this moment of the video on, the sound of a song can be heard, until the next part begins.
struct SoundPart
{
    double videoSeconds{};
    // Empty for silence.
    std::filesystem::path song;
    double songSeconds{};
};

// The sound of a video, put together from the songs that were playing. Belongs to one thread, which needs
// COM.
class SoundTrack
{
public:
    static constexpr int FrameRate = 48000;

    // Parts come in the order of the video.
    void Add(SoundPart part);
    // The next samples, pairs of left and right. Where nothing is playing, they are silent. Everything that
    // begins within them must have been added.
    [[nodiscard]] std::optional<slipway::FileError> Read(std::span<float> samples);

private:
    [[nodiscard]] std::optional<slipway::FileError> StartNextPart();

    std::deque<SoundPart> m_parts;
    std::filesystem::path m_song;
    std::optional<AudioDecoder> m_decoder;
    // In frames.
    int64_t m_place{};
};

} // namespace mirrie
