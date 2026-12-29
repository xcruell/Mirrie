#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include "Playback/Resampler.h"
#include "SampleSource.h"

namespace mirrie
{

// Turns a music file into samples, pairs of left and right. Finds out by the content of the file who can read
// it. Only reads, and belongs to one thread, which needs COM.
class AudioDecoder
{
public:
    // The samples come at this rate, whatever the file has.
    [[nodiscard]] static slipway::Result<AudioDecoder> Open(const std::filesystem::path& file, int frameRate);

    // Fills samples from the start and returns how many were filled. Less than all only at the end of the
    // song.
    [[nodiscard]] slipway::Result<size_t> Read(std::span<float> samples);
    // The next samples come from here, counted in frames.
    [[nodiscard]] std::optional<slipway::FileError> JumpTo(int64_t frame);
    // In frames. As the file claims, which may be a little wrong.
    [[nodiscard]] int64_t Length() const noexcept;

private:
    AudioDecoder(std::unique_ptr<SampleSource> source, int frameRate);

    std::unique_ptr<SampleSource> m_source;
    // Only if the rates differ.
    std::optional<Resampler> m_resampler;
    int64_t m_length{};
    // On the way from the source to the resampler.
    std::vector<float> m_piece;
    bool m_isSourceEmpty{};
};

} // namespace mirrie
