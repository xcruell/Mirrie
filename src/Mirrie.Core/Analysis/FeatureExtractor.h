#pragma once

#include <array>
#include <complex>
#include <functional>
#include <span>
#include <vector>

#include "Analysis/MusicFeatures.h"

namespace mirrie
{

// What can be measured in a short piece of sound, in decibels below full scale and without any judgement.
struct SoundFrame
{
    static constexpr float Silence = -120;

    float loudness{Silence};
    // Below 150 Hz, up to 2.5 kHz, and above.
    std::array<float, 3> bands{Silence, Silence, Silence};
    std::array<float, SpectrumBands> spectrum{};
    // The same range in finer steps, as whole decibels. The strongest frequency of each, or its neighbors
    // where the transform has none.
    std::array<int8_t, FineTones> tones{};
    // The center of gravity of the spectrum, from 0 for 100 Hz to 1 for 8 kHz.
    float brightness{};
    // The share of each pitch class, from C to B.
    std::array<float, 12> pitches{};
};

// Cuts sound into overlapping pieces, FeaturesPerSecond of them, and measures each. The frame with the number
// n is centered on the time n / FeaturesPerSecond, so it is finished about 20 milliseconds after that.
class FeatureExtractor
{
public:
    explicit FeatureExtractor(int frameRate);

    // Pairs of left and right. Calls found for each frame that is complete with them.
    void Push(std::span<const float> samples, const std::function<void(const SoundFrame&)>& found);

private:
    // One frequency of the transform.
    struct Bin
    {
        // Where it lies between the bands of the spectrum, as the lower band and the share of the upper one.
        int spectrumBand;
        float spectrumShare;
        int band;
        int pitch;
        float logFrequency;
    };

    [[nodiscard]] SoundFrame Measure();
    void MeasureTones(SoundFrame& frame) const;
    void Transform();

    int m_frameRate;
    size_t m_size;
    std::vector<float> m_window;
    std::vector<std::complex<float>> m_twiddles;
    std::vector<Bin> m_bins;
    // Where each tone begins between the frequencies of the transform. One more for the end of the last one.
    std::array<float, FineTones + 1> m_toneStarts{};
    // The latest samples of both sides together, as a ring.
    std::vector<float> m_recent;
    size_t m_position{};
    int64_t m_pushed{};
    int64_t m_measured{};
    int64_t m_nextEnd{};
    std::vector<std::complex<float>> m_values;
};

} // namespace mirrie
