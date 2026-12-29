#pragma once

#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>
#include <variant>

#include "SoundTrack.h"
#include "VideoFrames.h"

namespace mirrie
{

// Writes a video on a thread of its own, so that neither the picture nor the graphics card has to wait for
// the disk. Everything public belongs to one other thread.
class VideoWriter
{
public:
    // Never takes the place of a file that exists. The size has to be even.
    VideoWriter(std::filesystem::path file, PictureSize size);
    // Without Finish, the file stays useless.
    ~VideoWriter();
    VideoWriter(const VideoWriter&) = delete;
    VideoWriter& operator=(const VideoWriter&) = delete;

    // Before the first frame that belongs to it.
    void Add(SoundPart part);
    // Waits as long as too many others are on the way, unless they may be left out.
    void Add(VideoFrame frame, bool mayBeLeftOut);
    // Everything went wrong, so nothing more has to come.
    [[nodiscard]] bool HasFailed() const;
    // The video ends after so many seconds. Waits until it is complete, and throws what went wrong.
    void Finish(double seconds);

private:
    using Work = std::variant<SoundPart, VideoFrame>;

    void Run(const std::filesystem::path& file, PictureSize size);
    // Empty as soon as nothing more comes.
    [[nodiscard]] std::optional<Work> Next();
    void End(bool isComplete);

    mutable std::mutex m_lock;
    std::condition_variable m_changed;
    std::deque<Work> m_work;
    size_t m_waitingFrames{};
    bool m_isEnding{};
    bool m_isComplete{};
    double m_seconds{};
    std::exception_ptr m_failure;
    // Last member: it uses the others.
    std::thread m_thread;
};

} // namespace mirrie
