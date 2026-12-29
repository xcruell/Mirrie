#include "Analysis/SongFeatures.h"

#include <cmath>

namespace mirrie
{

void SongFeatures::AddLive(int64_t number, const MusicFeatures& features) noexcept
{
    m_live[static_cast<size_t>(number) % Remembered].Store({number + 1, features});
}

void SongFeatures::Adopt(std::shared_ptr<const SongAnalysis> analysis) noexcept
{
    m_analysis.store(std::move(analysis));
}

std::optional<MusicFeatures> SongFeatures::Find(int64_t number) const noexcept
{
    if (number < 0)
    {
        return std::nullopt;
    }
    const Entry entry = m_live[static_cast<size_t>(number) % Remembered].Load();
    return entry.mark == number + 1 ? std::optional{entry.features} : std::nullopt;
}

std::optional<MusicFeatures> SongFeatures::Live(double seconds) const noexcept
{
    const double place = seconds * FeaturesPerSecond;
    const double before = std::floor(place);
    const std::optional<MusicFeatures> from = Find(static_cast<int64_t>(before));
    const std::optional<MusicFeatures> to = Find(static_cast<int64_t>(before) + 1);
    if (from && to)
    {
        return Mix(*from, *to, static_cast<float>(place - before));
    }
    return from ? from : to;
}

std::shared_ptr<const SongAnalysis> SongFeatures::Analysis() const noexcept
{
    return m_analysis.load();
}

} // namespace mirrie
