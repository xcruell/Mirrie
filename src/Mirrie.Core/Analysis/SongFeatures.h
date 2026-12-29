#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "Analysis/MusicFeatures.h"
#include "Analysis/SongAnalysis.h"
#include "Slipway.Core/Threads/LatestValue.h"

namespace mirrie
{

// What is known about the song that is playing. At first only what the decoder has just seen, a little ahead
// of what is audible, and everything as soon as the analysis is ready. Any thread may read it.
class SongFeatures
{
public:
    // Only one thread. number counts from the start of the song, FeaturesPerSecond of them.
    void AddLive(int64_t number, const MusicFeatures& features) noexcept;
    void Adopt(std::shared_ptr<const SongAnalysis> analysis) noexcept;

    // Empty where nothing was decoded yet, or too long ago.
    [[nodiscard]] std::optional<MusicFeatures> Live(double seconds) const noexcept;
    // Null until it is ready.
    [[nodiscard]] std::shared_ptr<const SongAnalysis> Analysis() const noexcept;

private:
    struct Entry
    {
        // One more than the number, so that 0 means empty.
        int64_t mark{};
        MusicFeatures features;
    };

    // Longer than the decoder is ahead.
    static constexpr size_t Remembered = 1024;

    [[nodiscard]] std::optional<MusicFeatures> Find(int64_t number) const noexcept;

    std::vector<slipway::LatestValue<Entry>> m_live{Remembered};
    std::atomic<std::shared_ptr<const SongAnalysis>> m_analysis;
};

} // namespace mirrie
