#include "QualityControl.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

namespace
{

constexpr double PeriodSeconds = 0.5;
constexpr double TooBusy = 0.75;
constexpr double Easy = 0.4;
// Getting finer costs a guess, so it needs more patience than getting coarser.
constexpr int PeriodsUntilFiner = 8;
constexpr double Coarser = 0.85;
constexpr double SmallestShare = 0.35;
// More can hardly be seen in a moving picture, but costs a lot on a 4K screen.
constexpr double MostLines = 1440;
constexpr double SavingLines = 720;

} // namespace

void QualityControl::Choose(Quality quality) noexcept
{
    if (quality != m_quality)
    {
        *this = {};
        m_quality = quality;
    }
}

void QualityControl::Watch(double seconds, double busySeconds) noexcept
{
    m_seconds += seconds;
    m_busySeconds += busySeconds;
    if (m_quality != Quality::Automatic || m_seconds < PeriodSeconds)
    {
        return;
    }
    const double load = m_busySeconds / m_seconds;
    m_seconds = 0;
    m_busySeconds = 0;
    m_easyPeriods = load < Easy ? m_easyPeriods + 1 : 0;
    if (load > TooBusy)
    {
        m_share = std::max(m_share * Coarser, SmallestShare);
    }
    else if (m_easyPeriods >= PeriodsUntilFiner)
    {
        m_share = std::min(m_share / Coarser, 1.0);
        m_easyPeriods = 0;
    }
}

PictureSize QualityControl::InnerSize(PictureSize shown) const noexcept
{
    const double most = m_quality == Quality::High     ? shown.height
                        : m_quality == Quality::Saving ? SavingLines
                                                       : MostLines;
    const double share = std::min(m_share, most / std::max(shown.height, 1u));
    const auto shrink = [share](UINT length) {
        return std::max(static_cast<UINT>(std::lround(length * std::min(share, 1.0))), 1u);
    };
    return {shrink(shown.width), shrink(shown.height)};
}

} // namespace mirrie
