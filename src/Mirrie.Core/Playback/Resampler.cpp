#include "Playback/Resampler.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

#include <emmintrin.h>

#include "Slipway.Core/Domain/MultiplyDivide.h"

namespace mirrie
{

namespace
{

constexpr int64_t Phases = 512;
// More makes the edge between audible and silent frequencies steeper.
constexpr double Crossings = 32;
// Of the highest frequency that fits into the lower rate.
constexpr double Kept = 0.95;
// Of a Kaiser window. Lets nothing through that is louder than -90 dB.
constexpr double Steepness = 9;

double Bessel(double x) noexcept
{
    double sum = 1;
    double part = 1;
    for (int index = 1; part > sum * 1e-12; ++index)
    {
        part *= x * x / (4.0 * index * index);
        sum += part;
    }
    return sum;
}

} // namespace

Resampler::Resampler(int from, int to)
{
    const int common = std::gcd(from, to);
    m_from = from / common;
    m_to = to / common;
    const double cutoff = std::min(static_cast<double>(m_to) / static_cast<double>(m_from), 1.0) * Kept;
    m_reach = std::llround(std::ceil(Crossings / cutoff / 2)) * 2;

    const int64_t width = m_reach * 2;
    // One row more, so that there is always a next one.
    m_weights.resize(static_cast<size_t>((Phases + 1) * width));
    for (int64_t phase = 0; phase <= Phases; ++phase)
    {
        const std::span row =
            std::span{m_weights}.subspan(static_cast<size_t>(phase * width), static_cast<size_t>(width));
        double sum = 0;
        for (int64_t index = 0; index < width; ++index)
        {
            const double distance = static_cast<double>(index - m_reach + 1) -
                                    static_cast<double>(phase) / static_cast<double>(Phases);
            const double angle = std::numbers::pi * distance * cutoff;
            const double wave = std::abs(angle) < 1e-9 ? 1 : std::sin(angle) / angle;
            const double share = distance / static_cast<double>(m_reach);
            const double window =
                Bessel(Steepness * std::sqrt(std::max(1 - share * share, 0.0))) / Bessel(Steepness);
            row[static_cast<size_t>(index)] = static_cast<float>(wave * window);
            sum += wave * window;
        }
        // Otherwise the loudness would tremble a little.
        std::ranges::for_each(row, [sum](float& weight) { weight = static_cast<float>(weight / sum); });
    }
    (void)StartAt(0);
}

int64_t Resampler::LengthOf(int64_t frames) const noexcept
{
    return slipway::MultiplyDivide(frames, m_to, m_from, m_from - 1);
}

int64_t Resampler::StartAt(int64_t frame)
{
    m_next = frame;
    m_end = -1;
    m_inputStart = slipway::MultiplyDivide(frame, m_from, m_to) - m_reach + 1;
    const int64_t wanted = std::max<int64_t>(m_inputStart, 0);
    m_input.assign(static_cast<size_t>(wanted - m_inputStart) * 2, 0.0f);
    return wanted;
}

void Resampler::Add(std::span<const float> samples)
{
    // What lies too far back is not needed any more.
    const int64_t first = slipway::MultiplyDivide(m_next, m_from, m_to) - m_reach + 1;
    const auto have = static_cast<int64_t>(m_input.size() / 2);
    const int64_t superfluous = std::clamp<int64_t>(first - m_inputStart, 0, have);
    m_input.erase(m_input.begin(), m_input.begin() + static_cast<ptrdiff_t>(superfluous * 2));
    m_inputStart += superfluous;
    m_input.insert(m_input.end(), samples.begin(), samples.end());
}

void Resampler::Finish()
{
    m_end = m_inputStart + static_cast<int64_t>(m_input.size() / 2);
    m_input.resize(m_input.size() + static_cast<size_t>(m_reach) * 2, 0.0f);
}

const float* Resampler::WeightsAt(int64_t phase) const noexcept
{
    return m_weights.data() + phase * m_reach * 2;
}

size_t Resampler::Take(std::span<float> samples)
{
    const int64_t have = m_inputStart + static_cast<int64_t>(m_input.size() / 2);
    size_t filled = 0;
    while (filled + 1 < samples.size())
    {
        const int64_t place = slipway::MultiplyDivide(m_next, m_from, m_to);
        if (place + m_reach >= have || (m_end >= 0 && place >= m_end))
        {
            break;
        }
        // What is left of the place, in rows of weights.
        const int64_t rest = (m_next % m_to * (m_from % m_to)) % m_to * Phases;
        const float* const weights = WeightsAt(rest / m_to);
        const float* const nextWeights = weights + m_reach * 2;
        const __m128 share = _mm_set1_ps(static_cast<float>(rest % m_to) / static_cast<float>(m_to));
        const float* input = m_input.data() + (place - m_reach + 1 - m_inputStart) * 2;
        __m128 sum = _mm_setzero_ps();
        for (int64_t index = 0; index < m_reach * 2; index += 4, input += 8)
        {
            const __m128 before = _mm_loadu_ps(weights + index);
            const __m128 weight =
                _mm_add_ps(before, _mm_mul_ps(share, _mm_sub_ps(_mm_loadu_ps(nextWeights + index), before)));
            sum = _mm_add_ps(sum, _mm_mul_ps(_mm_unpacklo_ps(weight, weight), _mm_loadu_ps(input)));
            sum = _mm_add_ps(sum, _mm_mul_ps(_mm_unpackhi_ps(weight, weight), _mm_loadu_ps(input + 4)));
        }
        _mm_storel_pi(reinterpret_cast<__m64*>(samples.data() + filled),
                      _mm_add_ps(sum, _mm_movehl_ps(sum, sum)));
        filled += 2;
        ++m_next;
    }
    return filled;
}

} // namespace mirrie
