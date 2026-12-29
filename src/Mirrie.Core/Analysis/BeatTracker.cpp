#include "Analysis/BeatTracker.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>

#include "Analysis/MusicFeatures.h"

namespace mirrie
{

namespace
{

constexpr float SlowestTempo = 60;
constexpr float FastestTempo = 200;
constexpr float PerMinute = 60.0f * FeaturesPerSecond;

// Removes the average of the surroundings, so that only the strokes stand out, all about equally strong.
std::vector<float> Sharpen(std::span<const float> strokes)
{
    constexpr ptrdiff_t Reach = FeaturesPerSecond;
    // Below this, nothing strikes. A steady tone only trembles a little.
    constexpr double LeastEnergy = 0.05;
    const auto count = static_cast<ptrdiff_t>(strokes.size());
    std::vector<double> sums(strokes.size() + 1);
    std::inclusive_scan(strokes.begin(), strokes.end(), sums.begin() + 1, std::plus<double>{}, 0.0);
    std::vector<float> sharp(strokes.size());
    double energy = 0;
    for (ptrdiff_t index = 0; index < count; ++index)
    {
        const ptrdiff_t start = std::max<ptrdiff_t>(index - Reach, 0);
        const ptrdiff_t end = std::min(index + Reach + 1, count);
        const double average = (sums[end] - sums[start]) / static_cast<double>(end - start);
        sharp[index] = std::max(strokes[index] - static_cast<float>(average), 0.0f);
        energy += static_cast<double>(sharp[index]) * sharp[index];
    }
    const auto scale =
        static_cast<float>(1 / std::sqrt(std::max(energy / static_cast<double>(count), LeastEnergy)));
    for (float& value : sharp)
    {
        value *= scale;
    }
    return sharp;
}

// How well the strokes fit to themselves lag features later. 1 if nothing changes.
float Repetition(std::span<const float> strokes, size_t lag) noexcept
{
    float sum = 0;
    for (size_t index = lag; index < strokes.size(); ++index)
    {
        sum += strokes[index] * strokes[index - lag];
    }
    return sum / static_cast<float>(strokes.size() - lag);
}

struct Period
{
    float length{};
    float strength{};
};

Period FindPeriod(std::span<const float> strokes, float expectedTempo)
{
    const auto shortest = static_cast<size_t>(PerMinute / FastestTempo);
    const auto longest = static_cast<size_t>(PerMinute / SlowestTempo);
    // Beats rarely lie exactly on a feature.
    std::vector<float> blurred(strokes.size());
    for (size_t index = 1; index + 1 < strokes.size(); ++index)
    {
        blurred[index] = strokes[index - 1] / 4 + strokes[index] / 2 + strokes[index + 1] / 4;
    }
    std::vector<float> repetitions(longest * 4 + 2);
    for (size_t lag = 0; lag < repetitions.size(); ++lag)
    {
        repetitions[lag] = lag == 0 || lag >= shortest / 2 ? Repetition(blurred, lag) : 0;
    }
    // Strokes at random fit this well at any distance.
    const float chance =
        std::accumulate(repetitions.begin() + static_cast<ptrdiff_t>(shortest), repetitions.end(), 0.0f) /
        static_cast<float>(repetitions.size() - shortest);
    for (float& repetition : repetitions)
    {
        repetition = std::max(repetition - chance, 0.0f);
    }
    Period best;
    float bestScore = 0;
    for (size_t lag = shortest; lag <= longest; ++lag)
    {
        // A real beat also repeats after two and after four.
        const auto near = [&](size_t place) {
            return std::max({repetitions[place - 1], repetitions[place], repetitions[place + 1]});
        };
        const float strength = (repetitions[lag] * 2 + near(lag * 2) + near(lag * 4)) / 4;
        const float octaves = std::log2(PerMinute / static_cast<float>(lag) / expectedTempo);
        const float score = strength * std::exp(-octaves * octaves / 2);
        if (score > bestScore)
        {
            bestScore = score;
            best = {static_cast<float>(lag), strength / std::max(repetitions[0], 1e-6f)};
        }
    }
    // Twice as fast fits as well only if something strikes just as hard in between.
    constexpr float EquallyHard = 0.8f;
    const auto half = static_cast<size_t>(best.length / 2);
    if (half >= shortest)
    {
        const auto strongest = std::max_element(repetitions.begin() + static_cast<ptrdiff_t>(half) - 1,
                                                repetitions.begin() + static_cast<ptrdiff_t>(half) + 2);
        if (*strongest > repetitions[static_cast<size_t>(best.length)] * EquallyHard)
        {
            best.length = static_cast<float>(strongest - repetitions.begin());
        }
    }
    if (best.length > 0)
    {
        // Four beats later, the same error is only a quarter as large.
        const auto four = static_cast<size_t>(best.length) * 4;
        size_t exact = four;
        for (size_t lag = four - 3; lag <= std::min(four + 3, repetitions.size() - 2); ++lag)
        {
            exact = repetitions[lag] > repetitions[exact] ? lag : exact;
        }
        const float before = repetitions[exact - 1];
        const float after = repetitions[exact + 1];
        const float bend = before - 2 * repetitions[exact] + after;
        const float shift = bend < 0 ? std::clamp((before - after) / (2 * bend), -0.5f, 0.5f) : 0.0f;
        best.length = (static_cast<float>(exact) + shift) / 4;
    }
    return best;
}

std::vector<float> ChainBeats(std::span<const float> strokes, float period)
{
    // How much a beat costs that comes too early or too late.
    constexpr float Tightness = 100;
    const auto nearest = static_cast<size_t>(period / 2);
    const auto farthest = static_cast<size_t>(period * 2);
    std::vector<float> scores(strokes.begin(), strokes.end());
    std::vector<ptrdiff_t> previous(strokes.size(), -1);
    std::vector<float> costs(farthest + 1);
    for (size_t distance = nearest; distance <= farthest; ++distance)
    {
        const float deviation = std::log2(static_cast<float>(distance) / period);
        costs[distance] = Tightness * deviation * deviation;
    }
    for (size_t index = nearest; index < strokes.size(); ++index)
    {
        float best = 0;
        for (size_t distance = nearest; distance <= std::min(farthest, index); ++distance)
        {
            const float score = scores[index - distance] - costs[distance];
            if (score > best)
            {
                best = score;
                previous[index] = static_cast<ptrdiff_t>(index - distance);
            }
        }
        scores[index] += best;
    }
    // The chain ends within the last beat of the music.
    const size_t lastBeat = strokes.size() - std::min(strokes.size(), static_cast<size_t>(period) + 1);
    auto place = std::ranges::max_element(scores.begin() + static_cast<ptrdiff_t>(lastBeat), scores.end()) -
                 scores.begin();
    std::vector<float> beats;
    for (; place >= 0; place = previous[place])
    {
        beats.push_back(static_cast<float>(place));
    }
    std::ranges::reverse(beats);
    return beats;
}

} // namespace

BeatGrid FindBeats(std::span<const float> strokes, float expectedTempo)
{
    // Less than about five seconds do not repeat often enough.
    if (strokes.size() < FeaturesPerSecond * 5 ||
        std::ranges::all_of(strokes, [](float value) { return value <= 0; }))
    {
        return {};
    }
    const std::vector<float> sharp = Sharpen(strokes);
    const Period period = FindPeriod(sharp, expectedTempo);
    if (period.length <= 0)
    {
        return {};
    }
    constexpr float Doubtful = 0.05f;
    constexpr float Certain = 0.5f;
    return {.tempo = PerMinute / period.length,
            .confidence = std::clamp((period.strength - Doubtful) / (Certain - Doubtful), 0.0f, 1.0f),
            .beats = ChainBeats(sharp, period.length)};
}

} // namespace mirrie
