#include "Playback/SongClock.h"

#include <algorithm>

namespace mirrie
{

void SongClock::Add(const Change& change) noexcept
{
    std::ranges::rotate(m_written, m_written.begin() + 1);
    m_written.back() = change;
    m_changes.Store(m_written);
}

SongMoment SongClock::At(int64_t outputFrame) const noexcept
{
    const Changes changes = m_changes.Load();
    const auto later = std::ranges::find_if(
        changes, [outputFrame](const Change& change) { return change.outputFrame > outputFrame; });
    const Change& valid = later == changes.begin() ? changes.front() : *(later - 1);
    const int64_t passed = std::max<int64_t>(outputFrame - valid.outputFrame, 0) * valid.moving;
    return {valid.song,
            static_cast<double>(valid.songFrame + passed) /
                static_cast<double>(std::max<int64_t>(valid.frameRate, 1)),
            valid.moving != 0};
}

SongClock::Change SongClock::Latest() const noexcept
{
    return m_changes.Load().back();
}

} // namespace mirrie
