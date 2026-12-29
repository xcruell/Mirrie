#include "TestSound.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace mirrie::tests
{

namespace
{

constexpr double Turn = 2 * std::numbers::pi;

} // namespace

TestSound::TestSound(double seconds) : m_samples(static_cast<size_t>(seconds * SoundRate) * 2) {}

template <typename Sound> void TestSound::Add(double start, double end, Sound sound)
{
    const auto first = static_cast<size_t>(std::max(start, 0.0) * SoundRate);
    const size_t last = std::min(static_cast<size_t>(std::max(end, 0.0) * SoundRate), m_samples.size() / 2);
    for (size_t frame = first; frame < last; ++frame)
    {
        const auto value = static_cast<float>(sound(static_cast<double>(frame - first) / SoundRate));
        m_samples[frame * 2] += value;
        m_samples[frame * 2 + 1] += value;
    }
}

void TestSound::AddSine(double start, double end, double frequency, double volume)
{
    Add(start, end, [=](double time) { return volume * std::sin(Turn * frequency * time); });
}

void TestSound::AddSweep(double start, double end, double lowest, double highest, double volume)
{
    const double rate = std::log(highest / lowest) / (end - start);
    Add(start, end,
        [=](double time) { return volume * std::sin(Turn * lowest * (std::exp(rate * time) - 1) / rate); });
}

void TestSound::AddNoise(double start, double end, double volume)
{
    std::mt19937 random{11};
    std::uniform_real_distribution<double> values{-volume, volume};
    Add(start, end, [&](double) { return values(random); });
}

void TestSound::AddKick(double time, double volume)
{
    Add(time, time + 0.3, [=](double since) {
        return volume * std::exp(-since * 14) *
               std::sin(Turn * (50 * since + 2.5 * (1 - std::exp(-since * 40))));
    });
}

void TestSound::AddHat(double time, double volume)
{
    std::mt19937 random{5};
    std::uniform_real_distribution<double> values{-volume, volume};
    double before = 0;
    Add(time, time + 0.05, [&](double since) {
        const double value = values(random);
        // Without the low part of the noise.
        return (value - std::exchange(before, value)) * std::exp(-since * 90);
    });
}

void TestSound::Scale(double factor)
{
    for (float& sample : m_samples)
    {
        sample *= static_cast<float>(factor);
    }
}

const std::vector<float>& TestSound::Samples() const noexcept
{
    return m_samples;
}

TestSound TestSound::SongWithDrop(double seconds, double dropTime)
{
    TestSound sound{seconds};
    for (const double frequency : {220.0, 277.2, 329.6})
    {
        sound.AddSine(0, seconds, frequency, 0.05);
    }
    for (int step = 0; step < 16; ++step)
    {
        const double start = dropTime - 8 + step * 0.5;
        sound.AddNoise(start, start + 0.5, 0.005 * step);
    }
    constexpr double Beat = 60.0 / 128;
    for (int number = 0; dropTime + number * Beat < seconds; ++number)
    {
        const double time = dropTime + number * Beat;
        sound.AddKick(time, 0.6);
        sound.AddHat(time + Beat / 2, 0.2);
        sound.AddSine(time + Beat / 4, time + Beat, 55, 0.25);
    }
    return sound;
}

} // namespace mirrie::tests
