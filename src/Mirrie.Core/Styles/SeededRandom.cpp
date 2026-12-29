#include "Styles/SeededRandom.h"

namespace mirrie
{

SeededRandom::SeededRandom(uint64_t seed) noexcept : m_state{seed} {}

uint32_t SeededRandom::Next() noexcept
{
    // SplitMix64 by S. Vigna, in the public domain. The numbers of the standard library differ between
    // compilers.
    m_state += 0x9E3779B97F4A7C15;
    uint64_t value = m_state;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EB;
    return static_cast<uint32_t>((value ^ (value >> 31)) >> 32);
}

float SeededRandom::Share() noexcept
{
    // As many bits as a float can hold.
    return static_cast<float>(Next() >> 8) / static_cast<float>(1u << 24);
}

float SeededRandom::Between(float least, float most) noexcept
{
    return least + (most - least) * Share();
}

int SeededRandom::Whole(int least, int most) noexcept
{
    return least + static_cast<int>(Next() % static_cast<uint32_t>(most - least + 1));
}

} // namespace mirrie
