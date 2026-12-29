#pragma once

#include <cstdint>

#include "Playback/SongClock.h"

namespace mirrie
{

// The steps to draw before the next picture.
struct StepPlan
{
    // Counts from the start of the song.
    int64_t first{};
    int count{};
    // How far the picture is on the way from the step before to the last one, up to 1.
    float share{};
    // Where the picture is, counted like the steps.
    double place{};
};

// Keeps the steps of the pictures at the place of the music. While it pauses, they go on by themselves.
class StepTimer
{
public:
    // Farther behind or ahead, in seconds, the pictures leave out what is in between.
    static constexpr double UsualPatience = 0.25;

    // passed is the time in seconds since the last call.
    [[nodiscard]] StepPlan Next(const SongMoment& moment, double passed,
                                double patience = UsualPatience) noexcept;

private:
    int64_t m_song{};
    int64_t m_done{-1};
    double m_place{};
};

} // namespace mirrie
