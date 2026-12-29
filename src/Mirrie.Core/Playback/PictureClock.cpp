#include "Playback/PictureClock.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

// Windows puts the window together at the next refresh, and the one after that shows it.
constexpr double PeriodsAhead = 2;
constexpr double MostDeviation = 0.05;
constexpr double PeriodFollowing = 0.05;
constexpr double TimeFollowing = 0.1;

} // namespace

double PictureClock::Next(double now) noexcept
{
    const double passed = now - m_now;
    m_now = now;
    const double periods = std::max(std::round(passed / m_period), 1.0);
    const double expected = m_shown + periods * m_period;
    if (std::abs(now - expected) > MostDeviation)
    {
        // The first picture, or after a break.
        m_shown = now;
    }
    else
    {
        m_period = std::lerp(m_period, passed / periods, PeriodFollowing);
        m_shown = std::lerp(expected, now, TimeFollowing);
    }
    return m_shown + PeriodsAhead * m_period;
}

double PictureClock::Period() const noexcept
{
    return m_period;
}

} // namespace mirrie
