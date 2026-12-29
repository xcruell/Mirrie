#include "Playback/SoundBuffer.h"

#include <algorithm>

namespace mirrie
{

SoundBuffer::SoundBuffer(size_t frames) : m_capacity{frames}, m_samples(frames * 2) {}

uint64_t SoundBuffer::End() const noexcept
{
    return m_end.load(std::memory_order_acquire);
}

uint64_t SoundBuffer::Start() const noexcept
{
    return m_start.load(std::memory_order_acquire);
}

size_t SoundBuffer::Waiting() const noexcept
{
    const uint64_t start = Start();
    return static_cast<size_t>(End() - start);
}

size_t SoundBuffer::Free() const noexcept
{
    return m_capacity - Waiting();
}

void SoundBuffer::Write(std::span<const float> samples) noexcept
{
    const uint64_t end = m_end.load(std::memory_order_relaxed);
    const size_t place = static_cast<size_t>(end % m_capacity) * 2;
    const size_t first = std::min(samples.size(), m_samples.size() - place);
    std::ranges::copy(samples.first(first), m_samples.begin() + static_cast<ptrdiff_t>(place));
    std::ranges::copy(samples.subspan(first), m_samples.begin());
    m_end.store(end + samples.size() / 2, std::memory_order_release);
}

void SoundBuffer::Read(std::span<float> samples) noexcept
{
    const uint64_t start = m_start.load(std::memory_order_relaxed);
    const size_t place = static_cast<size_t>(start % m_capacity) * 2;
    const size_t first = std::min(samples.size(), m_samples.size() - place);
    const auto begin = m_samples.begin() + static_cast<ptrdiff_t>(place);
    std::copy_n(begin, first, samples.begin());
    std::copy_n(m_samples.begin(), samples.size() - first, samples.begin() + static_cast<ptrdiff_t>(first));
    m_start.store(start + samples.size() / 2, std::memory_order_release);
}

void SoundBuffer::SkipTo(uint64_t place) noexcept
{
    m_start.store(place, std::memory_order_release);
}

} // namespace mirrie
