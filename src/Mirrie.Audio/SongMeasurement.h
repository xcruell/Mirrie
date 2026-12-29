#pragma once

#include <stop_token>
#include <vector>

#include "Analysis/FeatureExtractor.h"
#include "AudioDecoder.h"

namespace mirrie
{

// Measures a whole file at once, for SongAnalysis. Much faster than playing it. Empty if it was stopped or
// the song is too long for an analysis.
[[nodiscard]] slipway::Result<std::vector<SoundFrame>> MeasureSong(const std::filesystem::path& file,
                                                                   std::stop_token stop = {});

} // namespace mirrie
