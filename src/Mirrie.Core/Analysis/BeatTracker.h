#pragma once

#include <span>
#include <vector>

namespace mirrie
{

struct BeatGrid
{
    // Beats a minute, 0 without any.
    float tempo{};
    // From 0 to 1.
    float confidence{};
    // The places of the beats, counted in features. In rising order.
    std::vector<float> beats;
};

// Finds the beat in how strongly something strikes at each moment, FeaturesPerSecond values a second. Works
// for a whole song as well as for the last few seconds of one.
//
// The tempo is the distance at which the strokes repeat best. The beats are then the chain that keeps this
// distance and meets as many strokes as possible (D. Ellis, "Beat Tracking by Dynamic Programming", 2007).
// expectedTempo is preferred if it fits about as well as another one, so that the tempo does not jump.
[[nodiscard]] BeatGrid FindBeats(std::span<const float> strokes, float expectedTempo = 120);

} // namespace mirrie
