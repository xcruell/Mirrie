#pragma once

#include "Styles/SeededRandom.h"

namespace mirrie
{

// A value that wanders between 0 and 1 over minutes and never stands still. Lets the rules of a style change
// by themselves, so that it looks different after a while.
class Drift
{
public:
    explicit Drift(SeededRandom& random) noexcept;

    // One step of the pictures later.
    float Step() noexcept;

private:
    void ChooseTarget() noexcept;

    SeededRandom m_random;
    float m_start{};
    float m_target{};
    // From 0 to 1.
    float m_way{};
    float m_pace{};
};

} // namespace mirrie
