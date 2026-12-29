#include "Playback/VideoTimeline.h"

#include <algorithm>
#include <cmath>

#include "Styles/StageValues.h"

namespace mirrie
{

bool VideoTimeline::Pass(const SongMoment& moment, double passed) noexcept
{
    // The clocks of the sound and of the pictures do not agree completely, least of all after a hitch.
    constexpr double MostDeviation = 0.1;
    const SongMoment before = m_moment;
    m_moment = moment;
    if (!m_hasStarted)
    {
        m_hasStarted = true;
        return true;
    }
    const double heard = moment.seconds - before.seconds;
    const bool isSame = moment.isMoving == before.isMoving && moment.song == before.song;
    const bool isGoingOn =
        isSame && (!moment.isMoving || (heard >= 0 && std::abs(heard - passed) < MostDeviation));
    m_seconds += isGoingOn && moment.isMoving ? heard : passed;
    return !isGoingOn;
}

double VideoTimeline::Seconds() const noexcept
{
    return m_seconds;
}

int64_t VideoTimeline::FrameOf(int64_t step, double place) noexcept
{
    const double wanted = m_seconds * StepsPerSecond + static_cast<double>(step) - place;
    if (!m_shift || std::abs(static_cast<double>(step + *m_shift) - wanted) > 1)
    {
        m_shift = std::llround(wanted) - step;
    }
    return std::max<int64_t>(step + *m_shift, 0);
}

std::optional<int64_t> VideoTimeline::NextFrame() noexcept
{
    const double place = m_seconds * StepsPerSecond;
    const auto last = static_cast<double>(m_lastFrame);
    // Screens never show exactly 60 pictures a second. Whatever comes slightly too early still counts.
    if (place < last + 0.5)
    {
        return std::nullopt;
    }
    m_lastFrame = std::max(m_lastFrame + 1, static_cast<int64_t>(place));
    return m_lastFrame;
}

} // namespace mirrie
