#include "Analysis/FeatureExtractor.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace mirrie
{

namespace
{

constexpr float LowestFrequency = 32;
constexpr float HighestFrequency = 16000;
// Tones outside of this range blur the pitch classes.
constexpr float LowestPitch = 110;
constexpr float HighestPitch = 4000;

float ToDecibels(float energy) noexcept
{
    return 10 * std::log10(std::max(energy, 1e-12f));
}

} // namespace

FeatureExtractor::FeatureExtractor(int frameRate)
    // About 43 milliseconds: long enough for low tones, short enough for quick strokes.
    : m_frameRate{frameRate}, m_size{std::bit_ceil(static_cast<size_t>(frameRate) / 32)}, m_window(m_size),
      m_twiddles(m_size / 2), m_bins(m_size / 2), m_recent(m_size),
      m_nextEnd{static_cast<int64_t>(m_size / 2)}, m_values(m_size)
{
    constexpr float Turn = 2 * std::numbers::pi_v<float>;
    for (size_t index = 0; index < m_size; ++index)
    {
        // Scaled so that a sine at full scale adds up to an energy of 1.
        const float angle = Turn * static_cast<float>(index) / static_cast<float>(m_size);
        m_window[index] = (1 - std::cos(angle)) * std::sqrt(4.0f / 3) / static_cast<float>(m_size);
    }
    for (size_t index = 0; index < m_twiddles.size(); ++index)
    {
        m_twiddles[index] = std::polar(1.0f, -Turn * static_cast<float>(index) / static_cast<float>(m_size));
    }
    const float octaves = std::log2(HighestFrequency / LowestFrequency);
    for (size_t tone = 0; tone < m_toneStarts.size(); ++tone)
    {
        const float share = (static_cast<float>(tone) - 0.5f) / (FineTones - 1);
        const float frequency = LowestFrequency * std::exp2(octaves * share);
        m_toneStarts[tone] = std::min(frequency * static_cast<float>(m_size) / static_cast<float>(frameRate),
                                      static_cast<float>(m_bins.size() - 1));
    }
    for (size_t index = 0; index < m_bins.size(); ++index)
    {
        const float frequency = std::max(static_cast<float>(index), 0.5f) * static_cast<float>(frameRate) /
                                static_cast<float>(m_size);
        const float place =
            std::clamp(std::log2(frequency / LowestFrequency) / octaves, 0.0f, 1.0f) * (SpectrumBands - 1);
        const int lower = std::min(static_cast<int>(place), static_cast<int>(SpectrumBands) - 2);
        const bool hasPitch = frequency >= LowestPitch && frequency <= HighestPitch;
        const int pitch = static_cast<int>(std::lround(12 * std::log2(frequency / 440))) + 9 + 120;
        m_bins[index] = {.spectrumBand = lower,
                         .spectrumShare = place - static_cast<float>(lower),
                         .band = frequency < 150    ? 0
                                 : frequency < 2500 ? 1
                                                    : 2,
                         .pitch = hasPitch ? pitch % 12 : -1,
                         .logFrequency = std::log2(frequency / 100) / std::log2(80.0f)};
    }
}

void FeatureExtractor::Push(std::span<const float> samples,
                            const std::function<void(const SoundFrame&)>& found)
{
    for (size_t index = 0; index + 1 < samples.size(); index += 2)
    {
        const float sample = (samples[index] + samples[index + 1]) / 2;
        // A damaged file may contain anything.
        m_recent[m_position] = std::isfinite(sample) ? std::clamp(sample, -4.0f, 4.0f) : 0;
        m_position = (m_position + 1) % m_size;
        if (++m_pushed == m_nextEnd)
        {
            found(Measure());
            ++m_measured;
            m_nextEnd = static_cast<int64_t>(m_size / 2) + m_measured * m_frameRate / FeaturesPerSecond;
        }
    }
}

SoundFrame FeatureExtractor::Measure()
{
    for (size_t index = 0; index < m_size; ++index)
    {
        m_values[index] = m_recent[(m_position + index) % m_size] * m_window[index];
    }
    Transform();

    SoundFrame frame;
    std::array<float, 3> bands{};
    std::array<float, SpectrumBands> spectrum{};
    float energy = 0;
    float center = 0;
    float centerWeight = 0;
    // The lowest one is only an offset of the recording.
    for (size_t index = 1; index < m_bins.size(); ++index)
    {
        const Bin& bin = m_bins[index];
        const float power = 2 * std::norm(m_values[index]);
        energy += power;
        bands[bin.band] += power;
        spectrum[bin.spectrumBand] += power * (1 - bin.spectrumShare);
        spectrum[bin.spectrumBand + 1] += power * bin.spectrumShare;
        // Amplitudes, because the energy of most music lies almost only in the bass.
        const float amplitude = std::sqrt(power);
        center += amplitude * bin.logFrequency;
        centerWeight += amplitude;
        if (bin.pitch >= 0)
        {
            frame.pitches[bin.pitch] += power;
        }
    }
    frame.loudness = ToDecibels(energy);
    std::ranges::transform(bands, frame.bands.begin(), ToDecibels);
    std::ranges::transform(spectrum, frame.spectrum.begin(), ToDecibels);
    MeasureTones(frame);
    frame.brightness = centerWeight > 0 ? std::clamp(center / centerWeight, 0.0f, 1.0f) : 0;
    const float loudest = std::ranges::max(frame.pitches);
    for (float& pitch : frame.pitches)
    {
        pitch = loudest > 1e-12f ? pitch / loudest : 0;
    }
    return frame;
}

void FeatureExtractor::MeasureTones(SoundFrame& frame) const
{
    const auto powerAt = [this](size_t index) { return 2 * std::norm(m_values[index]); };
    for (size_t tone = 0; tone < FineTones; ++tone)
    {
        const float start = m_toneStarts[tone];
        const float end = m_toneStarts[tone + 1];
        float power = 0;
        for (auto index = static_cast<size_t>(std::ceil(start)); static_cast<float>(index) < end; ++index)
        {
            power = std::max(power, powerAt(index));
        }
        const float middle = std::max((start + end) / 2, 1.0f);
        const auto lower = std::min(static_cast<size_t>(middle), m_bins.size() - 2);
        power = std::max(power,
                         std::lerp(powerAt(lower), powerAt(lower + 1), middle - static_cast<float>(lower)));
        frame.tones[tone] = static_cast<int8_t>(std::lround(ToDecibels(power)));
    }
}

void FeatureExtractor::Transform()
{
    for (size_t index = 1, reversed = 0; index < m_size; ++index)
    {
        size_t bit = m_size / 2;
        for (; (reversed & bit) != 0; bit /= 2)
        {
            reversed ^= bit;
        }
        reversed ^= bit;
        if (index < reversed)
        {
            std::swap(m_values[index], m_values[reversed]);
        }
    }
    for (size_t length = 2; length <= m_size; length *= 2)
    {
        const size_t half = length / 2;
        const size_t stride = m_size / length;
        for (size_t start = 0; start < m_size; start += length)
        {
            for (size_t index = 0; index < half; ++index)
            {
                const std::complex<float> even = m_values[start + index];
                const std::complex<float> value = m_values[start + index + half];
                const std::complex<float> turn = m_twiddles[index * stride];
                // Written out, because the multiplication of the library checks for infinity each time.
                const std::complex<float> odd{value.real() * turn.real() - value.imag() * turn.imag(),
                                              value.real() * turn.imag() + value.imag() * turn.real()};
                m_values[start + index] = even + odd;
                m_values[start + index + half] = even - odd;
            }
        }
    }
}

} // namespace mirrie
