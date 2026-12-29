#pragma once

#include <cstdint>
#include <optional>

#include "Playback/SongClock.h"

namespace mirrie
{

// Which moment of a video a picture belongs to, while it is recorded. As long as the music plays, it alone
// tells how much time has passed, so that sound and picture never drift apart. While it pauses, the video
// goes on with the time of the pictures.
class VideoTimeline
{
public:
    // One call for each picture, passed seconds after the last one. True if the sound does not simply go on:
    // it starts, stops, jumps, or belongs to another song. The first picture is the start of the video.
    [[nodiscard]] bool Pass(const SongMoment& moment, double passed) noexcept;
    // Of the picture.
    [[nodiscard]] double Seconds() const noexcept;

    // The frame in which this step is complete. place is the one of the picture, counted like the steps.
    // Steps that follow each other always get frames that do.
    [[nodiscard]] int64_t FrameOf(int64_t step, double place) noexcept;
    // The number of the frame that shows the picture. None if the one before has just been shown.
    [[nodiscard]] std::optional<int64_t> NextFrame() noexcept;

private:
    double m_seconds{};
    SongMoment m_moment;
    bool m_hasStarted{};
    // From the number of a step to the one of its frame.
    std::optional<int64_t> m_shift;
    int64_t m_lastFrame{-1};
};

} // namespace mirrie
