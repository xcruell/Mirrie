#pragma once

#include <vector>

#include "Analysis/FeatureShaper.h"

namespace mirrie
{

// The features of music of which only the past is known: while a song is not analyzed yet, or for sound that
// comes from another program. One call for each SoundFrame, in order.
class LiveFeatures
{
public:
    [[nodiscard]] MusicFeatures Next(const SoundFrame& frame);

private:
    void FollowLevels(const SoundFrame& frame) noexcept;
    void FollowBeat(MusicFeatures& features);
    void FollowCourse(const SoundFrame& frame, MusicFeatures& features) noexcept;

    SoundLevels m_levels;
    bool m_hasLevels{};
    FeatureShaper m_shaper;
    // The last seconds.
    std::vector<float> m_strokes;
    int64_t m_frames{};
    float m_tempo{};
    float m_confidence{};
    double m_beat{};
    // How far the beat is still off.
    double m_beatError{};
    float m_usualPower{SoundLevels::Quietest};
    float m_presentPower{SoundLevels::Quietest};
    float m_intensity{};
    float m_earlierIntensity{};
    float m_drop{};
    int m_framesSinceDrop{};
};

} // namespace mirrie
