#include "Rerendering.h"

namespace mirrie
{

namespace
{

// Gives the renderer what it had when the step was recorded.
class Replay
{
public:
    Replay(GraphicsDevice graphics, const Recording& recording)
        : m_renderer{graphics}, m_graphics{std::move(graphics)}, m_recording{recording}
    {
    }

    // Everything that belongs to frames up to this one.
    void PlayUpTo(int64_t frame)
    {
        const std::vector<RecordedStep>& steps = m_recording.steps;
        for (; m_next < steps.size() && steps[m_next].frame <= frame; ++m_next)
        {
            Prepare(steps[m_next]);
            m_last = &steps[m_next];
            m_renderer.Step(m_last->style, m_last->values, m_last->music);
        }
        if (m_last)
        {
            m_renderer.Show(nullptr, m_last->shownSize, m_last->values, 1, 1.0f / StepsPerSecond);
        }
    }

    [[nodiscard]] VisualRenderer& Renderer() noexcept
    {
        return m_renderer;
    }

private:
    void Prepare(const RecordedStep& step)
    {
        m_renderer.SetSize(step.innerSize);
        m_renderer.SetGuarded(step.isGuarded);
        m_renderer.SetLight(step.light);
        if (!m_last)
        {
            StateCarrier carrier = StateCarrier::Giving(m_graphics, m_recording.start);
            m_renderer.Carry(carrier);
        }
        if (step.cover && step.cover != m_cover)
        {
            m_cover = step.cover;
            m_renderer.SetCover(
                {static_cast<UINT>(m_cover->size.width), static_cast<UINT>(m_cover->size.height)},
                m_cover->pixels);
        }
        if (step.images != m_images)
        {
            m_images = step.images;
            m_renderer.SetImages(m_images ? m_images->size : PictureSize{},
                                 m_images ? std::span<const uint8_t>{m_images->pixels}
                                          : std::span<const uint8_t>{});
        }
    }

    VisualRenderer m_renderer;
    GraphicsDevice m_graphics;
    const Recording& m_recording;
    size_t m_next{};
    const RecordedStep* m_last{};
    std::shared_ptr<const slipway::Picture> m_cover;
    std::shared_ptr<const ImageSet> m_images;
};

} // namespace

bool RenderAgain(const Recording& recording, const std::filesystem::path& file,
                 const std::function<void(double share)>& progress, std::stop_token stop)
{
    const GraphicsDevice graphics = GraphicsDevice::Create();
    Replay replay{graphics, recording};
    VideoFrames frames{graphics, recording.size};
    VideoWriter writer{file, recording.size};
    for (const SoundPart& part : recording.sound)
    {
        writer.Add(part);
    }
    for (int64_t number = 0; number < recording.frames && !writer.HasFailed(); ++number)
    {
        if (stop.stop_requested())
        {
            return false;
        }
        replay.PlayUpTo(number);
        replay.Renderer().Film(frames, number);
        while (std::optional<VideoFrame> frame = frames.Take(false))
        {
            writer.Add(std::move(*frame), false);
        }
        progress(static_cast<double>(number + 1) / static_cast<double>(recording.frames));
    }
    while (std::optional<VideoFrame> frame = frames.Take(true))
    {
        writer.Add(std::move(*frame), false);
    }
    writer.Finish(static_cast<double>(recording.frames) / StepsPerSecond);
    return true;
}

} // namespace mirrie
