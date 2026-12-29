#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace mirrie
{

enum class Repeat
{
    Off,
    All,
    One,
};

struct QueuedSong
{
    // Stays the same while the song is in the queue, wherever it moves. Counts from 1.
    int64_t id{};
    std::filesystem::path file;
    // Is left out from now on.
    bool isUnreadable{};
};

// Which song comes when. Knows nothing about how they are played.
class PlayQueue
{
public:
    // Forgets everything before. Nothing is present until Select.
    void Replace(const std::vector<std::filesystem::path>& files);
    void Add(const std::vector<std::filesystem::path>& files);
    // If it is the present one, the song after it takes its place in the order, but not as the present one.
    void Remove(int64_t id);
    void Clear();
    // ids contains every song once, in the wanted order.
    void Arrange(const std::vector<int64_t>& ids);

    // In the order the user sees.
    [[nodiscard]] const std::vector<QueuedSong>& Songs() const noexcept;
    [[nodiscard]] const QueuedSong* Find(int64_t id) const noexcept;

    void Select(int64_t id);
    [[nodiscard]] std::optional<int64_t> Present() const noexcept;
    void MarkUnreadable(int64_t id);

    void SetRepeat(Repeat repeat) noexcept;
    [[nodiscard]] Repeat RepeatMode() const noexcept;
    // Goes on with the present song, and plays each of the others once in an order that seed decides.
    void Shuffle(uint64_t seed);
    void StopShuffling() noexcept;
    [[nodiscard]] bool IsShuffled() const noexcept;

    // What plays when the present song ends by itself.
    [[nodiscard]] std::optional<int64_t> Following() const noexcept;
    // Where the buttons lead. They leave a repeated song. Empty at the ends, unless everything repeats.
    [[nodiscard]] std::optional<int64_t> Next() const noexcept;
    [[nodiscard]] std::optional<int64_t> Previous() const noexcept;
    // Where playing starts without a present song.
    [[nodiscard]] std::optional<int64_t> First() const noexcept;

private:
    [[nodiscard]] QueuedSong* FindSong(int64_t id) noexcept;
    // The readable song that is next to the present one in the order. step is 1 or -1.
    [[nodiscard]] std::optional<int64_t> Neighbor(int step) const noexcept;
    void RestoreOrder();

    std::vector<QueuedSong> m_songs;
    // The ids as they are played.
    std::vector<int64_t> m_order;
    // Where the present song is in the order, or was before it was removed.
    size_t m_place{};
    std::optional<int64_t> m_present;
    std::optional<uint64_t> m_seed;
    Repeat m_repeat{Repeat::Off};
    int64_t m_lastId{};
};

} // namespace mirrie
