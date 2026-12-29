#include "StereoMix.h"

namespace mirrie
{

namespace
{

struct Share
{
    float left;
    float right;
};

Share ShareOf(char speaker) noexcept
{
    constexpr float Less = 0.7071f;
    switch (speaker)
    {
    case 'L':
        return {1, 0};
    case 'R':
        return {0, 1};
    case 'C':
        return {Less, Less};
    case 'l':
        return {Less, 0};
    case 'r':
        return {0, Less};
    case 'c':
        return {0.5f, 0.5f};
    default:
        return {0, 0};
    }
}

} // namespace

StereoMix::StereoMix(std::string_view speakers) noexcept : m_channels{speakers.size()}
{
    // Louder than the loudest channel would be too loud.
    Share sum{};
    for (const char speaker : speakers)
    {
        sum.left += ShareOf(speaker).left;
        sum.right += ShareOf(speaker).right;
    }
    for (size_t channel = 0; channel < m_channels; ++channel)
    {
        m_left[channel] = ShareOf(speakers[channel]).left / sum.left;
        m_right[channel] = ShareOf(speakers[channel]).right / sum.right;
    }
}

void StereoMix::Apply(std::span<const float> samples, std::span<float> stereo) const noexcept
{
    for (size_t frame = 0; frame < stereo.size() / 2; ++frame)
    {
        float left = 0;
        float right = 0;
        for (size_t channel = 0; channel < m_channels; ++channel)
        {
            const float sample = samples[frame * m_channels + channel];
            left += m_left[channel] * sample;
            right += m_right[channel] * sample;
        }
        stereo[frame * 2] = left;
        stereo[frame * 2 + 1] = right;
    }
}

} // namespace mirrie
