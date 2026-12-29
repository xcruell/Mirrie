#pragma once

#include <vector>

namespace mirrie::tests
{

// Generated music: pairs of left and right, SoundRate frames a second.
inline constexpr int SoundRate = 48000;

class TestSound
{
public:
    explicit TestSound(double seconds);

    void AddSine(double start, double end, double frequency, double volume);
    // Rises evenly in pitch.
    void AddSweep(double start, double end, double lowest, double highest, double volume);
    void AddNoise(double start, double end, double volume);
    void AddKick(double time, double volume);
    void AddHat(double time, double volume);
    void Scale(double factor);

    [[nodiscard]] const std::vector<float>& Samples() const noexcept;

    // Pads, a build-up with rising noise, and at dropTime a drop with bass, kicks and hats at 128 beats a
    // minute.
    [[nodiscard]] static TestSound SongWithDrop(double seconds, double dropTime);

private:
    template <typename Sound> void Add(double start, double end, Sound sound);

    std::vector<float> m_samples;
};

} // namespace mirrie::tests
