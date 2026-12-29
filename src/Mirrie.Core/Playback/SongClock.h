#pragma once

#include <array>
#include <cstdint>

#include "Slipway.Core/Threads/LatestValue.h"

namespace mirrie
{

// Where a song is at a moment.
struct SongMoment
{
    // Counts the opened songs, 0 before the first.
    int64_t song{};
    double seconds{};
    bool isMoving{};
};

// Which part of a song belongs to which frame of the output. The audio thread says when the song starts,
// stops or jumps, any other thread may ask.
class SongClock
{
public:
    struct Change
    {
        int64_t outputFrame{};
        int64_t songFrame{};
        int64_t frameRate{1};
        int64_t song{};
        // 1 while the song moves on, 0 while it stands still.
        int64_t moving{};
    };

    // Only the audio thread.
    void Add(const Change& change) noexcept;

    // outputFrame is one that is audible or about to be.
    [[nodiscard]] SongMoment At(int64_t outputFrame) const noexcept;
    // After everything that was rendered so far.
    [[nodiscard]] Change Latest() const noexcept;

private:
    // What is audible is slightly older than what is rendered. The latest change comes last.
    using Changes = std::array<Change, 4>;

    Changes m_written{};
    slipway::LatestValue<Changes> m_changes;
};

} // namespace mirrie
