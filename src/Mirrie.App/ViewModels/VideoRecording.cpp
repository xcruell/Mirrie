#include "pch.h"
#include "ViewModels/VideoRecording.h"

#include "Language/Texts.h"
#include "Rerendering.h"
#include "Slipway.Core/Platform/KnownFolders.h"
#include "Slipway.Core/Platform/WindowsShell.h"
#include "Slipway/Composition/UiThread.h"

namespace mirrie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Video";

// In a folder of its own below the videos of the user. Never the name of something that exists.
std::filesystem::path ChooseFile(const std::wstring& name)
{
    const auto folders = slipway::ComputerFolders();
    const auto videos = std::ranges::find(folders, slipway::SpecialFolder::Videos,
                                          &std::pair<slipway::SpecialFolder, std::filesystem::path>::first);
    const std::filesystem::path folder =
        (videos != folders.end() ? videos->second : slipway::UserDirectory()) / Identity.name;
    std::filesystem::create_directories(folder);
    const auto now = std::chrono::floor<std::chrono::seconds>(
        std::chrono::current_zone()->to_local(std::chrono::system_clock::now()));
    const std::wstring stem = std::format(L"{} {:%Y-%m-%d %H.%M.%S}", name, now);
    std::filesystem::path file = folder / (stem + L".mp4");
    for (int number = 2; std::filesystem::exists(file); ++number)
    {
        file = folder / std::format(L"{} ({}).mp4", stem, number);
    }
    return file;
}

std::filesystem::path FileForRendering(const std::filesystem::path& live)
{
    std::filesystem::path file = live;
    return file.replace_filename(live.stem().wstring() + L" (60 fps).mp4");
}

} // namespace

VideoRecording::VideoRecording(const UserSettings& settings, slipway::FileOperationService& files,
                               slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_settings{settings}, m_files{files}, m_notices{notices}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_thread{[&errors] { errors.ReportCurrentException(ErrorContext); }}
{
    Disconnect();
}

VideoRecording::~VideoRecording()
{
    for (const std::shared_ptr<Rendering>& rendering : m_renderings)
    {
        rendering->stop.request_stop();
    }
}

void VideoRecording::Connect(std::function<void(std::filesystem::path file)> record,
                             std::function<void()> changed)
{
    m_record = std::move(record);
    m_changed = std::move(changed);
}

void VideoRecording::Disconnect()
{
    m_record = [](auto&&) {};
    m_changed = [] {};
    m_isRunning = false;
}

bool VideoRecording::IsRunning() const noexcept
{
    return m_isRunning;
}

void VideoRecording::Toggle(const std::wstring& name)
{
    m_record(m_isRunning ? std::filesystem::path{} : ChooseFile(name));
    m_isRunning = !m_isRunning;
    m_changed();
}

void VideoRecording::Complete(std::shared_ptr<const Recording> recording)
{
    // It may also have stopped by itself.
    m_isRunning = false;
    m_changed();
    if (recording->frames == 0)
    {
        Discard(recording->file);
    }
    else if (m_settings.Current().rendersAgain)
    {
        Start(std::move(recording));
    }
    else
    {
        TellAbout(recording->file);
    }
}

void VideoRecording::Discard(const std::filesystem::path& file)
{
    m_isRunning = false;
    m_changed();
    if (std::filesystem::exists(file))
    {
        m_files.Recycle({file.wstring()}, [&errors = m_errors](const slipway::FileOperationOutcome& outcome) {
            if (outcome.error)
            {
                errors.Report(ErrorContext, outcome.error->Message());
            }
        });
    }
}

void VideoRecording::Start(std::shared_ptr<const Recording> recording)
{
    const auto rendering = std::make_shared<Rendering>();
    rendering->file = FileForRendering(recording->file);
    rendering->recording = std::move(recording);
    rendering->card = m_notices.ShowWork(CurrentTexts().renderingVideo(),
                                         [stop = rendering->stop]() mutable { stop.request_stop(); });
    rendering->card->Report(0, rendering->file.filename().wstring());
    m_renderings.push_back(rendering);
    m_thread.Post([this, rendering] { Render(rendering); });
}

void VideoRecording::Post(std::function<void()> action) const
{
    slipway::PostToUiThread(
        m_dispatcher, [exists = std::weak_ptr{m_exists}, &errors = m_errors, action = std::move(action)] {
            if (exists.lock())
            {
                errors.Guard(ErrorContext, action);
            }
        });
}

void VideoRecording::Render(const std::shared_ptr<Rendering>& rendering)
{
    auto tidyUp = wil::scope_exit([&] {
        // Whatever is there cannot be played.
        const slipway::FileOperationOutcome outcome = m_files.RecycleNow({rendering->file.wstring()});
        if (outcome.error)
        {
            Post([&errors = m_errors, message = outcome.error->Message()] {
                errors.Report(ErrorContext, message);
            });
        }
    });
    try
    {
        int shownPercent = 0;
        const auto report = [&](double share) {
            if (const int percent = static_cast<int>(share * 100); percent != shownPercent)
            {
                shownPercent = percent;
                Post([rendering, share] {
                    if (rendering->card)
                    {
                        rendering->card->Report(share, rendering->file.filename().wstring());
                    }
                });
            }
        };
        const bool isComplete =
            !rendering->stop.stop_requested() &&
            RenderAgain(*rendering->recording, rendering->file, report, rendering->stop.get_token());
        if (isComplete)
        {
            tidyUp.release();
        }
        Post([this, rendering, isComplete] { Finish(rendering, isComplete); });
    }
    catch (...)
    {
        Post([this, rendering, error = std::current_exception()] {
            Finish(rendering, false);
            std::rethrow_exception(error);
        });
    }
}

void VideoRecording::Finish(const std::shared_ptr<Rendering>& rendering, bool isComplete)
{
    rendering->card.reset();
    std::erase(m_renderings, rendering);
    // The live one is always there.
    TellAbout(isComplete ? rendering->file : rendering->recording->file);
}

void VideoRecording::TellAbout(const std::filesystem::path& file)
{
    const Texts& texts = CurrentTexts();
    m_notices.Show(texts.videoSaved(file.filename().wstring()),
                   slipway::Notices::Action{texts.openVideos(), [folder = file.parent_path().wstring()] {
                                                slipway::OpenWithWindows(folder);
                                            }});
}

} // namespace mirrie
