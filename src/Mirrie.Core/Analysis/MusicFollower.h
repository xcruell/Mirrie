#pragma once

#include "Analysis/SongFeatures.h"

namespace mirrie
{

// Turns what is known about a song into what the pictures get in each step, without any visible break: when
// the analysis becomes ready, when the music stops, and when it goes on. Even in silence, something moves.
// Belongs to the thread that draws.
class MusicFollower
{
public:
    // Another song. The picture stays.
    void StartSong() noexcept;

    // One call for each step of the pictures.
    [[nodiscard]] MusicFeatures Next(const SongFeatures& song, double seconds) noexcept;
    // While the music is paused, or nothing is open.
    [[nodiscard]] MusicFeatures Rest() noexcept;

private:
    [[nodiscard]] MusicFeatures Quieten() const noexcept;

    MusicFeatures m_last;
    float m_analysisShare{};
    float m_presence{};
};

} // namespace mirrie
