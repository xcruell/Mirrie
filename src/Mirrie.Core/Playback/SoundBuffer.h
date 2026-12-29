#pragma once

#include <atomic>
#include <cstdint>
#include <span>
#include <vector>

namespace mirrie
{

// Decoded sound on its way to the audio thread, pairs of left and right. One thread writes, one other reads.
// Neither ever waits. Places count all frames since the start of the program.
class SoundBuffer
{
public:
    explicit SoundBuffer(size_t frames);

    // For the writer.
    [[nodiscard]] uint64_t End() const noexcept;
    [[nodiscard]] size_t Free() const noexcept;
    // No more than are free.
    void Write(std::span<const float> samples) noexcept;

    // For the reader.
    [[nodiscard]] uint64_t Start() const noexcept;
    [[nodiscard]] size_t Waiting() const noexcept;
    // No more than are waiting.
    void Read(std::span<float> samples) noexcept;
    // Leaves out everything before this place, which must have been written or be the end.
    void SkipTo(uint64_t place) noexcept;

private:
    size_t m_capacity;
    std::vector<float> m_samples;
    std::atomic<uint64_t> m_start{};
    std::atomic<uint64_t> m_end{};
};

} // namespace mirrie
