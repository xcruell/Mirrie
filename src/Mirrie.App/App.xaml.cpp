#include "pch.h"
#include "App.xaml.h"

#include "Slipway/Composition/ProgramLanguage.h"
#include "Slipway/Updates/UpdateInstallation.h"

namespace winrt::Mirrie::implementation
{

namespace
{

// Mirrie.exe [--] <file, folder or playlist>...
std::vector<std::wstring> FilesToOpen()
{
    std::vector<std::wstring> files;
    for (const std::wstring_view argument : std::span{__wargv, static_cast<size_t>(__argc)}.subspan(1))
    {
        if (argument != L"--" && !argument.empty())
        {
            // Another running instance may be in a different folder.
            files.push_back(std::filesystem::absolute(argument).wstring());
        }
    }
    return files;
}

} // namespace

App::App()
{
    // XAML raises this for exceptions that nobody has caught. The state of the program is unknown then, so it
    // says what happened and still ends.
    UnhandledException([this](auto&&, Microsoft::UI::Xaml::UnhandledExceptionEventArgs const& args) {
        if (m_services)
        {
            m_services->errors.Report(L"Unexpected error", args.Message());
        }
    });
}

void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
{
    try
    {
        if (!Start())
        {
            Exit();
        }
    }
    catch (...)
    {
        if (m_services)
        {
            m_services->errors.ReportCurrentException(L"Startup");
        }
        else
        {
            // There is no log yet, but the user still has to learn why nothing appears.
            slipway::ErrorReporter::ShowMessage(mirrie::Identity, L"Startup",
                                                slipway::DescribeCurrentException());
        }
        Exit();
    }
}

bool App::Start()
{
    // Like Windows, until the settings are read.
    slipway::ApplyLanguage({});
    const auto options = slipway::StartOptions::Parse(GetCommandLineW());
    const std::vector<std::wstring> files =
        options.BelongsToUpdate() ? std::vector<std::wstring>{} : FilesToOpen();
    // The new version that installs itself runs beside the old one.
    if (!options.installation)
    {
        m_instance.emplace(mirrie::Identity.name);
        if (m_instance->HandOver(files))
        {
            return false;
        }
    }
    m_services = std::make_unique<mirrie::Services>();
    slipway::ApplyLanguage(m_services->settings.Current().shared.language);
    if (slipway::ContinueUpdate(
            {mirrie::Identity, m_services->internetThread, m_services->files, m_services->errors, {}},
            options, m_services->updates, [strong = get_strong()] { strong->Exit(); }))
    {
        return true;
    }
    OpenWindow(std::nullopt);
    m_instance->Receive(
        [this](std::vector<std::wstring> later) {
            m_window->ComeToFront();
            if (!later.empty())
            {
                m_services->playback.OpenFromOutside(later);
            }
        },
        [this] { m_services->errors.ReportCurrentException(L"Another start"); });
    if (!files.empty())
    {
        m_services->playback.OpenFromOutside(files);
    }
    slipway::FileTypeRegistration{mirrie::Identity, slipway::StartedProgram(mirrie::Identity)}.Renew(
        mirrie::OfferedFiles());
    m_services->logger.Write(
        slipway::LogLevel::Info, L"Startup",
        std::format(L"Mirrie started on Windows build {}", m_services->platform.WindowsBuild()));
    return true;
}

void App::OpenWindow(std::optional<MainWindow::Takeover> takeover)
{
    m_window = make_self<MainWindow>(
        *m_services, [strong = get_strong()] { strong->ChangeLanguage(); }, std::move(takeover));
    m_window->Activate();
}

void App::ChangeLanguage()
{
    m_services->languageChange.Apply([strong = get_strong()](std::function<void()> arrived) {
        const auto previous = strong->m_window;
        strong->OpenWindow(previous->HandOver(std::move(arrived)));
        return previous.as<Microsoft::UI::Xaml::Window>();
    });
}

} // namespace winrt::Mirrie::implementation
