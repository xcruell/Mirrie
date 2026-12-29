#pragma once

#include <span>
#include <vector>

#include "Analysis/FeatureExtractor.h"
#include "Analysis/MusicFeatures.h"

namespace mirrie
{

// The features of a whole song. Knows what is still to come, such as the next drop. Never changes, so any
// thread may read it.
class SongAnalysis
{
public:
    // Longer pieces would need too much memory. They only get LiveFeatures.
    static constexpr int LongestMinutes = 30;

    // All frames of the song, in order.
    explicit SongAnalysis(std::span<const SoundFrame> frames);

    // In seconds. Before the start and after the end, as at the start and the end.
    [[nodiscard]] MusicFeatures At(double time) const noexcept;
    // In seconds, in order.
    [[nodiscard]] const std::vector<double>& Drops() const noexcept;

private:
    void PlaceBeats(std::span<const float> strokes);
    void FindCourse(std::span<const float> strokes);
    void DescribeCourse(std::span<const float> intensities, const std::vector<size_t>& drops);

    std::vector<MusicFeatures> m_features;
    std::vector<double> m_drops;
};

} // namespace mirrie
