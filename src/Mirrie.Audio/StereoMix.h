#pragma once

#include <array>
#include <span>
#include <string_view>

namespace mirrie
{

// Turns the channels of a file into left and right.
class StereoMix
{
public:
    static constexpr int MostChannels = 8;

    // One letter for each channel, see the lists below.
    explicit StereoMix(std::string_view speakers) noexcept;

    // As many frames as fit into stereo. The channels take turns in samples.
    void Apply(std::span<const float> samples, std::span<float> stereo) const noexcept;

private:
    size_t m_channels;
    std::array<float, MostChannels> m_left{};
    std::array<float, MostChannels> m_right{};
};

// L, R and C are in front, l, r and c on the sides or behind, and B is for the deepest sounds.
using SpeakerLists = std::array<std::string_view, StereoMix::MostChannels>;
// For one channel, two channels and so on.
inline constexpr SpeakerLists UsualSpeakers{"C",     "LR",     "LRC",     "LRlr",
                                            "LRClr", "LRCBlr", "LRCBclr", "LRCBlrlr"};
inline constexpr SpeakerLists VorbisSpeakers{"C",     "LR",     "LCR",     "LRlr",
                                             "LCRlr", "LCRlrB", "LCRlrcB", "LCRlrlrB"};

} // namespace mirrie
