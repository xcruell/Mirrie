#pragma once

#include "Composition/UserSettings.h"
#include "LiveRecording.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Controls/Notices.h"

namespace mirrie
{

// Turns what is shown into a video, and draws it once more afterwards without any hitch, if the user wants
// that. Use it only on the UI thread.
class VideoRecording
{
public:
    VideoRecording(const UserSettings& settings, slipway::FileOperationService& files,
                   slipway::Notices& notices, slipway::ErrorReporter& errors);
    // Stops drawing at once. The live video is complete by then.
    ~VideoRecording();
    VideoRecording(const VideoRecording&) = delete;
    VideoRecording& operator=(const VideoRecording&) = delete;

    // record starts with this file, or stops without one. changed runs after a recording has started or
    // stopped.
    void Connect(std::function<void(std::filesystem::path file)> record, std::function<void()> changed);
    void Disconnect();

    [[nodiscard]] bool IsRunning() const noexcept;
    // name is the one of the song.
    void Toggle(const std::wstring& name);
    // The answers to that.
    void Complete(std::shared_ptr<const Recording> recording);
    void Discard(const std::filesystem::path& file);

private:
    struct Rendering
    {
        std::shared_ptr<const Recording> recording;
        std::filesystem::path file;
        std::stop_source stop;
        std::unique_ptr<slipway::RunningWork> card;
    };

    void Start(std::shared_ptr<const Recording> recording);
    // On the thread below.
    void Render(const std::shared_ptr<Rendering>& rendering);
    void Finish(const std::shared_ptr<Rendering>& rendering, bool isComplete);
    void Post(std::function<void()> action) const;
    void TellAbout(const std::filesystem::path& file);

    const UserSettings& m_settings;
    slipway::FileOperationService& m_files;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::shared_ptr<bool> m_exists{std::make_shared<bool>(true)};
    std::function<void(std::filesystem::path)> m_record;
    std::function<void()> m_changed;
    bool m_isRunning{};
    std::vector<std::shared_ptr<Rendering>> m_renderings;
    // Last member: it uses the others.
    slipway::ShellThread m_thread;
};

} // namespace mirrie
