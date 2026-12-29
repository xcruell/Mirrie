#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace mirrie
{

// Brings sound to another rate without changing how it sounds, pairs of left and right. Hits every frame
// exactly, so that jumps and the change from song to song stay clean.
class Resampler
{
public:
    Resampler(int from, int to);

    // How many frames come out of so many.
    [[nodiscard]] int64_t LengthOf(int64_t frames) const noexcept;

    // The next frame to take is this one. Returns the frame of the source that has to be added next.
    int64_t StartAt(int64_t frame);
    void Add(std::span<const float> samples);
    // Nothing more will be added.
    void Finish();
    // Returns how many samples were filled. Less than all if more has to be added first, or at the end.
    [[nodiscard]] size_t Take(std::span<float> samples);

private:
    [[nodiscard]] const float* WeightsAt(int64_t phase) const noexcept;

    int64_t m_from;
    int64_t m_to;
    // How many frames of the source count on each side of the wanted place. Even.
    int64_t m_reach;
    // For places between two frames of the source, one row after the other.
    std::vector<float> m_weights;

    std::vector<float> m_input;
    // The frame of the source with which m_input starts. Before the song, there is silence.
    int64_t m_inputStart{};
    int64_t m_next{};
    // The length of the source, as soon as that is known.
    int64_t m_end{-1};
};

} // namespace mirrie
