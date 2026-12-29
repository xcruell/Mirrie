#include "Playback/Afterglow.h"

#include <algorithm>

namespace mirrie
{

namespace
{

constexpr double SecondsUntilFade = 20;
constexpr double SecondsToFade = 8;
constexpr double SecondsToReturn = 0.6;

} // namespace

void Afterglow::Renew() noexcept
{
    m_secondsLeft = SecondsUntilFade;
}

void Afterglow::Pass(double passed, bool isMoving) noexcept
{
    if (isMoving)
    {
        Renew();
    }
    const bool isLit = m_secondsLeft > 0;
    m_secondsLeft = std::max(m_secondsLeft - passed, 0.0);
    m_light = std::clamp(m_light + (isLit ? passed / SecondsToReturn : -passed / SecondsToFade), 0.0, 1.0);
}

float Afterglow::Light() const noexcept
{
    // Starts and ends softly.
    return static_cast<float>(m_light * m_light * (3 - 2 * m_light));
}

bool Afterglow::IsDark() const noexcept
{
    return m_secondsLeft == 0 && m_light == 0;
}

} // namespace mirrie
