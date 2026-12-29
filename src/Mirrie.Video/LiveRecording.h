#pragma once

#include <memory>
#include <vector>

#include "ImageSet.h"
#include "Playback/VideoTimeline.h"
#include "RendererState.h"
#include "Slipway.Core/Domain/Picture.h"
#include "Styles/StyleCatalog.h"
#include "VideoWriter.h"
#include "VisualRenderer.h"

namespace mirrie
{

// Everything that the renderer got for one step.
struct RecordedStep
{
    // In which frame of the video its picture belongs.
    int64_t frame{};
    StyleId style{};
    StageValues values;
    MusicFeatures music;
    float light{1};
    bool isGuarded{true};
    PictureSize innerSize;
    PictureSize shownSize;
    std::shared_ptr<const slipway::Picture> cover;
    std::shared_ptr<const ImageSet> images;
};

// What was recorded. Enough to draw the same pictures again, without any that came too late.
struct Recording
{
    std::filesystem::path file;
    PictureSize size;
    // Before the first step.
    RendererState start;
    std::vector<RecordedStep> steps;
    std::vector<SoundPart> sound;
    int64_t frames{};
};

// Turns what is shown into a video while it is shown. Belongs to the thread that draws.
class LiveRecording
{
public:
    // renderer has drawn everything before the recording, and shown at least one picture of this size.
    LiveRecording(std::filesystem::path file, VisualRenderer& renderer, GraphicsDevice graphics,
                  PictureSize shown);

    // Once for each picture that is shown, before its steps. file is the one of the song.
    void Pass(const SongMoment& moment, double passed, const std::filesystem::path& file);
    // place is the one of the picture, counted like the steps.
    void Keep(RecordedStep step, int64_t number, double place);
    // After the picture was shown.
    void Film(VisualRenderer& renderer);
    [[nodiscard]] double Seconds() const noexcept;
    // Nothing more can be written, for example because the disk is full.
    [[nodiscard]] bool HasFailed() const;
    // Waits until the video is complete. Throws what went wrong.
    [[nodiscard]] Recording Finish();

private:
    GraphicsDevice m_graphics;
    Recording m_recording;
    VideoTimeline m_timeline;
    VideoFrames m_frames;
    VideoWriter m_writer;
};

// Of the video, for a picture of this size: even, and not larger than what players can show.
[[nodiscard]] PictureSize VideoSizeFor(PictureSize shown) noexcept;

} // namespace mirrie
