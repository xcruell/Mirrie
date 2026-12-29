#include "Playback/StepTimer.h"

#include <algorithm>
#include <cmath>

#include "Styles/StageValues.h"

namespace mirrie
{

namespace
{

// More would only make a slow computer even slower.
constexpr int MostSteps = 4;

} // namespace

StepPlan StepTimer::Next(const SongMoment& moment, double passed, double patience) noexcept
{
    const double place =
        moment.isMoving ? moment.seconds * StepsPerSecond : m_place + passed * StepsPerSecond;
    const auto wanted = static_cast<int64_t>(std::ceil(place));
    if (moment.song != m_song || std::abs(place - static_cast<double>(m_done)) > patience * StepsPerSecond)
    {
        m_song = moment.song;
        m_done = wanted - 1;
    }
    const StepPlan plan{.first = m_done + 1,
                        .count = static_cast<int>(std::clamp<int64_t>(wanted - m_done, 0, MostSteps)),
                        .share =
                            static_cast<float>(1 - std::clamp(static_cast<double>(wanted) - place, 0.0, 1.0)),
                        .place = place};
    m_done += plan.count;
    m_place = std::min(place, static_cast<double>(m_done));
    return plan;
}

} // namespace mirrie
