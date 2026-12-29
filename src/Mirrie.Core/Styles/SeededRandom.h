#pragma once

#include <cstdint>

namespace mirrie
{

// The only source of chance. The same seed always gives the same numbers, on every computer.
class SeededRandom
{
public:
    explicit SeededRandom(uint64_t seed) noexcept;

    [[nodiscard]] uint32_t Next() noexcept;
    // From 0 up to, but not including, 1.
    [[nodiscard]] float Share() noexcept;
    [[nodiscard]] float Between(float least, float most) noexcept;
    // From least to most, both included.
    [[nodiscard]] int Whole(int least, int most) noexcept;

private:
    uint64_t m_state;
};

} // namespace mirrie
