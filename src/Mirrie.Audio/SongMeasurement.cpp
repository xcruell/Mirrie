#include "SongMeasurement.h"

#include "Analysis/SongAnalysis.h"

namespace mirrie
{

slipway::Result<std::vector<SoundFrame>> MeasureSong(const std::filesystem::path& file, std::stop_token stop)
{
    constexpr int FrameRate = 48000;
    constexpr size_t MostFrames = size_t{SongAnalysis::LongestMinutes} * 60 * FeaturesPerSecond;
    slipway::Result<AudioDecoder> opened = AudioDecoder::Open(file, FrameRate);
    if (!opened.HasValue())
    {
        return opened.Error();
    }
    AudioDecoder decoder = std::move(opened).Value();
    FeatureExtractor extractor{FrameRate};
    std::vector<SoundFrame> frames;
    std::vector<float> samples(FrameRate);
    for (size_t count = samples.size(); count == samples.size();)
    {
        const slipway::Result<size_t> read = decoder.Read(samples);
        if (!read.HasValue())
        {
            return read.Error();
        }
        count = read.Value();
        // The length that a file claims may be wrong.
        if (stop.stop_requested() || frames.size() > MostFrames)
        {
            return std::vector<SoundFrame>{};
        }
        extractor.Push(std::span{samples}.first(count),
                       [&](const SoundFrame& frame) { frames.push_back(frame); });
    }
    return frames;
}

} // namespace mirrie
