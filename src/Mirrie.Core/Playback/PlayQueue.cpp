#include "Playback/PlayQueue.h"

#include <algorithm>
#include <cassert>
#include <utility>

#include "Styles/SeededRandom.h"

namespace mirrie
{

namespace
{

void Mix(std::vector<int64_t>& ids, size_t start, SeededRandom& random)
{
    for (size_t index = start; index + 1 < ids.size(); ++index)
    {
        const int other = random.Whole(static_cast<int>(index), static_cast<int>(ids.size()) - 1);
        std::swap(ids[index], ids[static_cast<size_t>(other)]);
    }
}

} // namespace

void PlayQueue::Replace(const std::vector<std::filesystem::path>& files)
{
    Clear();
    Add(files);
}

void PlayQueue::Add(const std::vector<std::filesystem::path>& files)
{
    const size_t before = m_order.size();
    for (const std::filesystem::path& file : files)
    {
        m_songs.push_back({.id = ++m_lastId, .file = file});
        m_order.push_back(m_lastId);
    }
    if (m_seed)
    {
        // What was planned before stays.
        SeededRandom random{*m_seed + static_cast<uint64_t>(m_lastId)};
        Mix(m_order, before, random);
    }
}

void PlayQueue::Remove(int64_t id)
{
    std::erase_if(m_songs, [id](const QueuedSong& song) { return song.id == id; });
    const auto place = std::ranges::find(m_order, id);
    if (place == m_order.end())
    {
        return;
    }
    if (static_cast<size_t>(place - m_order.begin()) < m_place)
    {
        --m_place;
    }
    m_order.erase(place);
    if (m_present == id)
    {
        m_present.reset();
    }
}

void PlayQueue::Clear()
{
    m_songs.clear();
    m_order.clear();
    m_place = 0;
    m_present.reset();
}

void PlayQueue::Arrange(const std::vector<int64_t>& ids)
{
    assert(ids.size() == m_songs.size());
    std::vector<QueuedSong> arranged;
    for (const int64_t id : ids)
    {
        if (const QueuedSong* const song = Find(id))
        {
            arranged.push_back(*song);
        }
    }
    m_songs = std::move(arranged);
    if (!m_seed)
    {
        RestoreOrder();
    }
}

void PlayQueue::RestoreOrder()
{
    m_order.clear();
    std::ranges::transform(m_songs, std::back_inserter(m_order), &QueuedSong::id);
    if (m_present)
    {
        m_place = static_cast<size_t>(std::ranges::find(m_order, *m_present) - m_order.begin());
    }
}

const std::vector<QueuedSong>& PlayQueue::Songs() const noexcept
{
    return m_songs;
}

const QueuedSong* PlayQueue::Find(int64_t id) const noexcept
{
    const auto song = std::ranges::find(m_songs, id, &QueuedSong::id);
    return song == m_songs.end() ? nullptr : &*song;
}

QueuedSong* PlayQueue::FindSong(int64_t id) noexcept
{
    return const_cast<QueuedSong*>(std::as_const(*this).Find(id));
}

void PlayQueue::Select(int64_t id)
{
    const auto place = std::ranges::find(m_order, id);
    if (place != m_order.end())
    {
        m_present = id;
        m_place = static_cast<size_t>(place - m_order.begin());
    }
}

std::optional<int64_t> PlayQueue::Present() const noexcept
{
    return m_present;
}

void PlayQueue::MarkUnreadable(int64_t id)
{
    if (QueuedSong* const song = FindSong(id))
    {
        song->isUnreadable = true;
    }
}

void PlayQueue::SetRepeat(Repeat repeat) noexcept
{
    m_repeat = repeat;
}

Repeat PlayQueue::RepeatMode() const noexcept
{
    return m_repeat;
}

void PlayQueue::Shuffle(uint64_t seed)
{
    m_seed = seed;
    RestoreOrder();
    size_t start = 0;
    if (m_present)
    {
        std::swap(m_order[0], m_order[m_place]);
        m_place = 0;
        start = 1;
    }
    SeededRandom random{seed};
    Mix(m_order, start, random);
}

void PlayQueue::StopShuffling() noexcept
{
    m_seed.reset();
    RestoreOrder();
}

bool PlayQueue::IsShuffled() const noexcept
{
    return m_seed.has_value();
}

std::optional<int64_t> PlayQueue::Neighbor(int step) const noexcept
{
    const auto count = static_cast<int64_t>(m_order.size());
    // After the present song was removed, the next one already lies at its place.
    int64_t place = static_cast<int64_t>(m_place) + (m_present || step < 0 ? step : 0);
    for (int64_t tries = 0; tries < count; ++tries, place += step)
    {
        if (place < 0 || place >= count)
        {
            if (m_repeat != Repeat::All)
            {
                return std::nullopt;
            }
            place = (place + count) % count;
        }
        const int64_t id = m_order[static_cast<size_t>(place)];
        if (const QueuedSong* const song = Find(id); song && !song->isUnreadable)
        {
            return id;
        }
    }
    return std::nullopt;
}

std::optional<int64_t> PlayQueue::Following() const noexcept
{
    const QueuedSong* const present = m_present ? Find(*m_present) : nullptr;
    return m_repeat == Repeat::One && present && !present->isUnreadable ? m_present : Neighbor(1);
}

std::optional<int64_t> PlayQueue::Next() const noexcept
{
    return Neighbor(1);
}

std::optional<int64_t> PlayQueue::Previous() const noexcept
{
    return Neighbor(-1);
}

std::optional<int64_t> PlayQueue::First() const noexcept
{
    for (const int64_t id : m_order)
    {
        if (!Find(id)->isUnreadable)
        {
            return id;
        }
    }
    return std::nullopt;
}

} // namespace mirrie
