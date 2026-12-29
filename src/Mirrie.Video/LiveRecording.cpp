#include "LiveRecording.h"

#include <algorithm>
#include <cmath>

namespace mirrie
{

PictureSize VideoSizeFor(PictureSize shown) noexcept
{
    // The limits of H.264 that all graphics cards share.
    constexpr double Widest = 4096;
    constexpr double Highest = 2304;
    const double share = std::min({1.0, Widest / shown.width, Highest / shown.height});
    const auto even = [share](UINT length) {
        return std::max(static_cast<UINT>(std::lround(length * share / 2 - 0.25)) * 2, 2u);
    };
    return {even(shown.width), even(shown.height)};
}

LiveRecording::LiveRecording(std::filesystem::path file, VisualRenderer& renderer, GraphicsDevice graphics,
                             PictureSize shown)
    : m_graphics{std::move(graphics)}, m_recording{.file = file, .size = VideoSizeFor(shown)},
      m_frames{m_graphics, m_recording.size}, m_writer{std::move(file), m_recording.size}
{
    StateCarrier carrier = StateCarrier::Taking(m_graphics, m_recording.start);
    renderer.Carry(carrier);
}

void LiveRecording::Pass(const SongMoment& moment, double passed, const std::filesystem::path& file)
{
    if (m_timeline.Pass(moment, passed))
    {
        SoundPart part{.videoSeconds = m_timeline.Seconds()};
        if (moment.isMoving)
        {
            part.song = file;
            part.songSeconds = moment.seconds;
        }
        m_recording.sound.push_back(part);
        m_writer.Add(std::move(part));
    }
}

void LiveRecording::Keep(RecordedStep step, int64_t number, double place)
{
    step.frame = m_timeline.FrameOf(number, place);
    m_recording.steps.push_back(std::move(step));
}

void LiveRecording::Film(VisualRenderer& renderer)
{
    if (const std::optional<int64_t> number = m_timeline.NextFrame())
    {
        m_recording.frames = *number + 1;
        renderer.Film(m_frames, *number);
    }
    while (std::optional<VideoFrame> frame = m_frames.Take(false))
    {
        m_writer.Add(std::move(*frame), true);
    }
}

double LiveRecording::Seconds() const noexcept
{
    return m_timeline.Seconds();
}

bool LiveRecording::HasFailed() const
{
    return m_writer.HasFailed();
}

Recording LiveRecording::Finish()
{
    // What is still on a lost graphics card is gone. Everything before it is not.
    if (SUCCEEDED(m_graphics.device->GetDeviceRemovedReason()))
    {
        while (std::optional<VideoFrame> frame = m_frames.Take(true))
        {
            m_writer.Add(std::move(*frame), false);
        }
    }
    m_writer.Finish(static_cast<double>(m_recording.frames) / StepsPerSecond);
    return std::move(m_recording);
}

} // namespace mirrie
