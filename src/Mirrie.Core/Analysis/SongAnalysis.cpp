#include "Analysis/SongAnalysis.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "Analysis/BeatTracker.h"
#include "Analysis/FeatureShaper.h"

namespace mirrie
{

namespace
{

// The value that this share of all others does not exceed.
float Percentile(std::vector<float> values, float share)
{
    const auto place = values.begin() + static_cast<ptrdiff_t>(share * static_cast<float>(values.size() - 1));
    std::ranges::nth_element(values, place);
    return *place;
}

SoundLevels LevelsOf(std::span<const SoundFrame> frames)
{
    constexpr float LoudShare = 0.92f;
    std::vector<float> values(frames.size());
    const auto level = [&](auto&& value, float least) {
        std::ranges::transform(frames, values.begin(), value);
        return std::max(Percentile(values, LoudShare), least);
    };
    SoundLevels levels;
    levels.loudness = level([](const SoundFrame& frame) { return frame.loudness; }, SoundLevels::Quietest);
    for (size_t band = 0; band < levels.bands.size(); ++band)
    {
        levels.bands[band] = level([band](const SoundFrame& frame) { return frame.bands[band]; },
                                   levels.loudness - SoundLevels::QuietestBands[band]);
    }
    for (size_t band = 0; band < SpectrumBands; ++band)
    {
        levels.spectrum[band] = level([band](const SoundFrame& frame) { return frame.spectrum[band]; },
                                      levels.loudness - SoundLevels::QuietestSpectrum);
    }
    return levels;
}

// Quick averages over any part.
class Averages
{
public:
    explicit Averages(std::span<const float> values) : m_sums(values.size() + 1)
    {
        for (size_t index = 0; index < values.size(); ++index)
        {
            m_sums[index + 1] = m_sums[index] + values[index];
        }
    }

    // Only what lies within the song. 0 for nothing.
    [[nodiscard]] float Between(ptrdiff_t start, ptrdiff_t end) const noexcept
    {
        const auto count = static_cast<ptrdiff_t>(m_sums.size()) - 1;
        start = std::clamp<ptrdiff_t>(start, 0, count);
        end = std::clamp<ptrdiff_t>(end, 0, count);
        return end > start
                   ? static_cast<float>((m_sums[end] - m_sums[start]) / static_cast<double>(end - start))
                   : 0;
    }

private:
    std::vector<double> m_sums;
};

} // namespace

SongAnalysis::SongAnalysis(std::span<const SoundFrame> frames)
{
    if (frames.empty())
    {
        return;
    }
    const SoundLevels levels = LevelsOf(frames);
    FeatureShaper shaper;
    std::vector<float> strokes;
    strokes.reserve(frames.size());
    m_features.reserve(frames.size());
    for (const SoundFrame& frame : frames)
    {
        m_features.push_back(shaper.Shape(frame, levels));
        strokes.push_back(shaper.Stroke());
    }
    PlaceBeats(strokes);
    FindCourse(strokes);
}

MusicFeatures SongAnalysis::At(double time) const noexcept
{
    if (m_features.empty())
    {
        return {};
    }
    const double place =
        std::clamp(time * FeaturesPerSecond, 0.0, static_cast<double>(m_features.size() - 1));
    const auto index = static_cast<size_t>(place);
    const size_t next = std::min(index + 1, m_features.size() - 1);
    return Mix(m_features[index], m_features[next], static_cast<float>(place - static_cast<double>(index)));
}

const std::vector<double>& SongAnalysis::Drops() const noexcept
{
    return m_drops;
}

void SongAnalysis::PlaceBeats(std::span<const float> strokes)
{
    const BeatGrid grid = FindBeats(strokes);
    if (grid.beats.empty())
    {
        return;
    }
    // A bar most likely starts where the bass strikes hardest.
    std::array<float, 4> accents{};
    for (size_t number = 0; number < grid.beats.size(); ++number)
    {
        const auto place = static_cast<size_t>(grid.beats[number]);
        const size_t end = std::min(place + 6, m_features.size());
        for (size_t index = place < 3 ? 0 : place - 3; index < end; ++index)
        {
            accents[number % 4] += m_features[index].lowOnset;
        }
    }
    const auto downbeat = std::ranges::max_element(accents) - accents.begin();
    const double length = 60.0 * FeaturesPerSecond / grid.tempo;
    // So many whole bars before the first beat that no number is negative.
    const double first = 4 * std::ceil(grid.beats.front() / length / 4 + 1) - static_cast<double>(downbeat);
    size_t next = 0;
    for (size_t index = 0; index < m_features.size(); ++index)
    {
        const auto place = static_cast<double>(index);
        while (next < grid.beats.size() && grid.beats[next] <= place)
        {
            ++next;
        }
        double beat = 0;
        if (next == 0)
        {
            beat = first - (grid.beats.front() - place) / length;
        }
        else if (next == grid.beats.size())
        {
            beat = first + static_cast<double>(next - 1) + (place - grid.beats.back()) / length;
        }
        else
        {
            const double start = grid.beats[next - 1];
            beat = first + static_cast<double>(next - 1) + (place - start) / (grid.beats[next] - start);
        }
        m_features[index].beat = beat;
        m_features[index].tempo = grid.tempo;
        m_features[index].beatConfidence = grid.confidence;
    }
}

void SongAnalysis::FindCourse(std::span<const float> strokes)
{
    constexpr auto Second = static_cast<ptrdiff_t>(FeaturesPerSecond);
    const auto count = static_cast<ptrdiff_t>(m_features.size());
    const float usualStroke = std::max(Averages{strokes}.Between(0, count) * 2, 0.01f);
    std::vector<float> powers(m_features.size());
    for (size_t index = 0; index < powers.size(); ++index)
    {
        const MusicFeatures& features = m_features[index];
        powers[index] = features.loudness * 0.45f + features.bass * 0.35f +
                        std::min(strokes[index] / usualStroke, 1.0f) * 0.2f;
    }
    const Averages averages{powers};

    // A drop is where the next seconds are much stronger than the ones before.
    constexpr float LeastContrast = 0.14f;
    std::vector<float> contrasts(powers.size());
    for (ptrdiff_t index = Second * 3; index < count - Second; ++index)
    {
        contrasts[index] =
            averages.Between(index, index + Second * 4) - averages.Between(index - Second * 5 / 2, index);
    }
    std::vector<size_t> drops;
    for (ptrdiff_t index = 0; index < count; ++index)
    {
        const auto start = contrasts.begin() + std::max<ptrdiff_t>(index - Second * 6, 0);
        const auto end = contrasts.begin() + std::min(index + Second * 6, count);
        if (contrasts[index] > LeastContrast && std::max_element(start, end) == contrasts.begin() + index)
        {
            // On the stroke with which it starts.
            const auto near = strokes.begin() + std::max<ptrdiff_t>(index - Second / 4, 0);
            const auto far = strokes.begin() + std::min(index + Second / 4, count);
            drops.push_back(static_cast<size_t>(std::max_element(near, far) - strokes.begin()));
        }
    }

    std::vector<float> intensities(powers.size());
    for (ptrdiff_t index = 0; index < count; ++index)
    {
        intensities[index] = averages.Between(index - Second * 3 / 2, index + Second * 3 / 2);
    }
    const float low = Percentile(intensities, 0.05f);
    const float high = Percentile(intensities, 0.95f);
    // A song that is always the same stays in the middle, instead of making much of small differences.
    const float range = std::max(high - low, 0.3f);
    for (float& intensity : intensities)
    {
        intensity = std::clamp((intensity - (low + high) / 2) / range + 0.5f, 0.0f, 1.0f);
    }
    DescribeCourse(intensities, drops);
}

void SongAnalysis::DescribeCourse(std::span<const float> intensities, const std::vector<size_t>& drops)
{
    constexpr float LongestBuildUp = 12;
    constexpr float DropSeconds = 1.5f;
    constexpr float ClimaxIntensity = 0.65f;
    constexpr ptrdiff_t Second = FeaturesPerSecond;
    for (const size_t drop : drops)
    {
        m_drops.push_back(static_cast<double>(drop) / FeaturesPerSecond);
    }
    const auto count = static_cast<ptrdiff_t>(m_features.size());
    size_t next = 0;
    for (ptrdiff_t index = 0; index < count; ++index)
    {
        MusicFeatures& features = m_features[index];
        while (next < drops.size() && static_cast<ptrdiff_t>(drops[next]) <= index)
        {
            ++next;
        }
        const float before = intensities[std::max<ptrdiff_t>(index - Second * 2, 0)];
        const float after = intensities[std::min(index + Second * 2, count - 1)];
        features.intensity = intensities[index];
        if (next > 0)
        {
            const auto since = static_cast<float>(index - static_cast<ptrdiff_t>(drops[next - 1]));
            features.drop = std::exp(-since / (FeaturesPerSecond * DropSeconds));
        }
        if (next < drops.size())
        {
            features.secondsToDrop =
                static_cast<float>(static_cast<ptrdiff_t>(drops[next]) - index) / FeaturesPerSecond;
            features.buildUp = std::clamp(1 - features.secondsToDrop / LongestBuildUp, 0.0f, 1.0f);
        }
        features.course = features.buildUp > 0                   ? Course::BuildUp
                          : features.intensity > ClimaxIntensity ? Course::Climax
                          : after < before - 0.15f               ? Course::Fall
                                                                 : Course::Calm;
    }
}

} // namespace mirrie
