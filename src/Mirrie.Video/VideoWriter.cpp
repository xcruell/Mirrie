#include "VideoWriter.h"

#include <algorithm>
#include <cmath>

#include <wil/result.h>

#include "Slipway.Core/Audio/Limiter.h"
#include "VideoFile.h"

namespace mirrie
{

namespace
{

// A few pictures of memory, enough for a disk that hesitates.
constexpr size_t MostWaitingFrames = 12;

// Turns the songs into the sound of the file, up to the wanted moment.
class SoundCopy
{
public:
    void Add(SoundPart part)
    {
        m_track.Add(std::move(part));
    }

    void CopyUpTo(double seconds, VideoFile& file)
    {
        const int64_t end = std::llround(seconds * SoundTrack::FrameRate);
        while (m_done < end)
        {
            constexpr int64_t PieceFrames = 1024;
            m_piece.resize(static_cast<size_t>(std::min(end - m_done, PieceFrames)) * 2);
            if (const std::optional<slipway::FileError> error = m_track.Read(m_piece))
            {
                THROW_HR(HRESULT_FROM_WIN32(error->code));
            }
            m_done += static_cast<int64_t>(m_piece.size() / 2);
            m_limiter.Process(m_piece);
            m_whole.resize(m_piece.size());
            std::ranges::transform(m_piece, m_whole.begin(), [](float sample) {
                return static_cast<int16_t>(std::lround(std::clamp(sample, -1.0f, 1.0f) * 32767));
            });
            file.AddSound(m_whole);
        }
    }

private:
    SoundTrack m_track;
    slipway::Limiter m_limiter;
    std::vector<float> m_piece;
    std::vector<int16_t> m_whole;
    int64_t m_done{};
};

} // namespace

VideoWriter::VideoWriter(std::filesystem::path file, PictureSize size)
{
    m_thread = std::thread{[this, file = std::move(file), size] {
        try
        {
            Run(file, size);
        }
        catch (...)
        {
            const std::scoped_lock lock{m_lock};
            m_failure = std::current_exception();
            m_work.clear();
            m_waitingFrames = 0;
            m_changed.notify_all();
        }
    }};
}

VideoWriter::~VideoWriter()
{
    if (m_thread.joinable())
    {
        End(false);
    }
}

void VideoWriter::End(bool isComplete)
{
    {
        const std::scoped_lock lock{m_lock};
        m_isEnding = true;
        m_isComplete = isComplete;
    }
    m_changed.notify_all();
    m_thread.join();
}

void VideoWriter::Add(SoundPart part)
{
    {
        const std::scoped_lock lock{m_lock};
        m_work.emplace_back(std::move(part));
    }
    m_changed.notify_all();
}

void VideoWriter::Add(VideoFrame frame, bool mayBeLeftOut)
{
    {
        std::unique_lock lock{m_lock};
        if (mayBeLeftOut && m_waitingFrames >= MostWaitingFrames)
        {
            return;
        }
        m_changed.wait(lock, [this] { return m_failure || m_waitingFrames < MostWaitingFrames; });
        if (m_failure)
        {
            // Finish tells about it.
            return;
        }
        ++m_waitingFrames;
        m_work.emplace_back(std::move(frame));
    }
    m_changed.notify_all();
}

bool VideoWriter::HasFailed() const
{
    const std::scoped_lock lock{m_lock};
    return m_failure != nullptr;
}

void VideoWriter::Finish(double seconds)
{
    {
        const std::scoped_lock lock{m_lock};
        m_seconds = seconds;
    }
    End(true);
    if (m_failure)
    {
        std::rethrow_exception(m_failure);
    }
}

std::optional<VideoWriter::Work> VideoWriter::Next()
{
    std::unique_lock lock{m_lock};
    m_changed.wait(lock, [this] { return m_isEnding || !m_work.empty(); });
    if (m_work.empty() || (m_isEnding && !m_isComplete))
    {
        return std::nullopt;
    }
    Work work = std::move(m_work.front());
    m_work.pop_front();
    if (std::holds_alternative<VideoFrame>(work))
    {
        --m_waitingFrames;
        m_changed.notify_all();
    }
    return work;
}

void VideoWriter::Run(const std::filesystem::path& file, PictureSize size)
{
    const auto apartment = wil::CoInitializeEx(COINIT_MULTITHREADED);
    VideoFile video{file, size};
    SoundCopy sound;
    while (std::optional<Work> work = Next())
    {
        if (SoundPart* const part = std::get_if<SoundPart>(&*work))
        {
            sound.Add(std::move(*part));
            continue;
        }
        const VideoFrame& frame = std::get<VideoFrame>(*work);
        // Frames come after the sound that belongs to them, or a player would have to search for it.
        sound.CopyUpTo(static_cast<double>(frame.number) / VideoFile::FramesPerSecond, video);
        video.AddFrame(frame.number, frame.pixels);
    }
    const std::scoped_lock lock{m_lock};
    if (m_isComplete)
    {
        sound.CopyUpTo(m_seconds, video);
        video.Finish();
    }
}

} // namespace mirrie
