#include "Styles/Drift.h"

#include <cmath>

#include "Styles/StageValues.h"

namespace mirrie
{

Drift::Drift(SeededRandom& random) noexcept : m_random{random.Next()}, m_target{m_random.Share()}
{
    ChooseTarget();
    m_way = m_random.Share();
}

void Drift::ChooseTarget() noexcept
{
    constexpr float ShortestSeconds = 35;
    constexpr float LongestSeconds = 90;
    constexpr float LeastWay = 0.35f;
    m_start = m_target;
    // Always a clear distance away, wrapped around the ends of the range.
    m_target = std::fmod(m_start + m_random.Between(LeastWay, 1 - LeastWay), 1.0f);
    m_pace = 1 / (m_random.Between(ShortestSeconds, LongestSeconds) * StepsPerSecond);
    m_way = 0;
}

float Drift::Step() noexcept
{
    m_way += m_pace;
    if (m_way >= 1)
    {
        ChooseTarget();
    }
    return std::lerp(m_start, m_target, m_way * m_way * (3 - 2 * m_way));
}

} // namespace mirrie
