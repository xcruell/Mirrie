#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <winrt/Microsoft.UI.Interop.h>

#include "Language/Texts.h"
#include "Playback/SongFiles.h"
#include "Slipway/Controls/StartPage.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Settings/Welcome.h"
#include "Slipway/Settings/WhatsNew.h"
#include "Themes/Icons.h"

namespace winrt::Mirrie::implementation
{

namespace Icon = mirrie::Icon;
using namespace Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* PlaylistEnding = L".m3u8";
constexpr const wchar_t* OldPlaylistEnding = L".m3u";

} // namespace

MainWindow::MainWindow(mirrie::Services& services, std::function<void()> changeLanguage,
                       std::optional<Takeover> takeover)
    : m_services{services}, m_changeLanguage{std::move(changeLanguage)}, m_takeover{std::move(takeover)}
{
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    ConnectWindow();
    ConnectPicture();
    AddCommands();
    m_controls->ShowRecording(false);
    AcceptFiles();
    Arrange();
    slipway::TellAboutUpdate(WindowSurface(), mirrie::Identity.name, mirrie::Version,
                             {m_services.settings, m_services.dialogs, m_services.notices,
                              m_services.scrolling, m_services.errors});
    slipway::WelcomeAtFirstStart(
        WindowSurface(), mirrie::Identity.name, Icon::Mirrie,
        {m_services.settings, m_services.themes, m_services.icons, m_services.dialogs, m_services.errors},
        m_changeLanguage);
    // Before that, there is no place for a dialog.
    WindowSurface().Loaded(m_services.errors.Handler(
        get_weak(), L"First start", [](MainWindow& self, auto&&, auto&&) { self.WarnAboutFlashes(); }));
    if (auto takeover = std::exchange(m_takeover, std::nullopt))
    {
        if (takeover->isShowingSettings)
        {
            ToggleSettings();
            m_settingsPage->OpenLanguage();
        }
        m_frame->TakePlace(takeover->place, std::move(takeover->arrived));
        return;
    }
    m_frame->Restore(m_services.settings.Current().shared.window);
}

std::function<void()> MainWindow::WithSelf(void (MainWindow::*action)())
{
    return [weakSelf = get_weak(), action] {
        if (const auto self = weakSelf.get())
        {
            ((*self).*action)();
        }
    };
}

void MainWindow::ConnectWindow()
{
    m_frame = std::make_unique<slipway::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                     m_services.platform, m_services.errors);
    m_glass = make_self<slipway::DesktopGlass>(AppWindow(), m_frame->Backdrop(), DesktopLayer(),
                                               m_services.wallpaper, m_services.errors);
    m_services.themes.Connect(WindowSurface(), {DesktopLayer(), ImageLayer(), PaneSurface()}, m_glass);
    m_services.background->Connect(ImageLayer(), {.row = 1, .rows = 2});
    m_services.notices.Connect(WindowSurface(), L"NoticesAboveBarMargin");
    m_services.chooser.Connect(WindowSurface());
    TitleBarView().Logo(m_services.icons.Get(Icon::Mirrie));
    Activated([weakSelf = get_weak()](auto&&, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->m_services.errors.Guard(L"Glass", [&] { self->m_glass->Refresh(); });
        }
    });
    Closed([weakSelf = get_weak()](auto&&, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->Finish();
        }
    });
}

void MainWindow::ConnectPicture()
{
    m_picture = std::make_unique<mirrie::PictureView>(m_services.playback, m_services.picture,
                                                      m_services.video, m_services.logger, m_services.errors);
    PictureHost().Child(m_picture->Element());
    m_controls = std::make_unique<mirrie::ControlBar>(
        m_services.playback, m_services.picture, m_services.icons, m_services.errors,
        mirrie::QueuePanel::Actions{.addSongs =
                                        [weakSelf = get_weak()] {
                                            if (const auto self = weakSelf.get())
                                            {
                                                self->OpenFiles(mirrie::Placing::AtTheEnd);
                                            }
                                        },
                                    .savePlaylist =
                                        [weakSelf = get_weak()] {
                                            if (const auto self = weakSelf.get())
                                            {
                                                self->SavePlaylist();
                                            }
                                        }});
    m_mediaControls = std::make_unique<mirrie::MediaControls>(
        Microsoft::UI::GetWindowFromWindowId(AppWindow().Id()), m_services.playback, m_services.errors);
    ControlHost().Child(m_controls->Element());
    m_floating = std::make_unique<mirrie::FloatingControls>(
        WindowSurface(), std::vector<UIElement>{TitlePlate(), TitleBarView(), m_controls->Element()},
        [this] { return m_services.playback.Song() && m_services.playback.IsPlaying() && !m_settingsPage; },
        m_services.errors);
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_picture->Update();
            self->m_controls->Update();
            self->m_mediaControls->Update();
        }
    };
    m_services.video.Connect([this](std::filesystem::path file) { m_picture->Record(std::move(file)); },
                             [this] { m_controls->ShowRecording(m_services.video.IsRunning()); });
    m_services.picture.Connect(update, [this] { return m_picture->Shown(); });
    m_services.playback.Connect({.songChanged = WithSelf(&MainWindow::SongChanged),
                                 .infoChanged = WithSelf(&MainWindow::InfoChanged),
                                 .queueChanged = WithSelf(&MainWindow::QueueChanged),
                                 .stateChanged = update});
    QueueChanged();
    m_picture->Element().DoubleTapped(
        m_services.errors.Handler(get_weak(), L"Full screen", [](MainWindow& self, auto&&, auto&&) {
            self.ShowFullScreen(!self.IsFullScreen());
        }));
}

void MainWindow::SongChanged()
{
    m_services.picture.StartSong(m_services.playback.Name());
    m_mediaControls->ShowSong();
    m_floating->Show();
    Arrange();
}

void MainWindow::InfoChanged()
{
    m_services.picture.UseInfo(m_services.playback.Info());
    m_mediaControls->ShowSong();
    ShowTitle();
}

void MainWindow::QueueChanged()
{
    m_controls->UpdateQueue();
    m_mediaControls->Update();
}

void MainWindow::ShowTitle()
{
    const std::wstring title =
        m_services.playback.Song()
            ? std::format(L"{} - {}", m_services.playback.Title(), mirrie::Identity.name)
            : mirrie::Identity.name;
    Title(title);
    TitleBarView().Title(title);
}

void MainWindow::Arrange()
{
    const bool hasSong = m_services.playback.Song() != nullptr;
    const bool isPictureFree = hasSong && !m_settingsPage;
    ShowTitle();
    const auto visibility = [](bool isVisible) {
        return isVisible ? Visibility::Visible : Visibility::Collapsed;
    };
    m_picture->Show(isPictureFree);
    TitlePlate().Visibility(visibility(isPictureFree && !IsFullScreen()));
    ControlHost().Visibility(visibility(isPictureFree));
    PageHost().Visibility(visibility(!isPictureFree));
    if (m_settingsPage)
    {
        PageHost().Child(m_settingsPage->Element());
        return;
    }
    if (hasSong)
    {
        PageHost().Child(nullptr);
        return;
    }
    const mirrie::Texts& texts = mirrie::CurrentTexts();
    PageHost().Child(
        slipway::CreateStartPage({.logo = Icon::Mirrie,
                                  .title = texts.emptyTitle(),
                                  .hint = texts.emptyHint(),
                                  .actions = {{texts.open(),
                                               [weakSelf = get_weak()] {
                                                   if (const auto self = weakSelf.get())
                                                   {
                                                       self->OpenFiles(mirrie::Placing::Replace);
                                                   }
                                               }}},
                                  .recentTitle = texts.recentFiles(),
                                  .fileIcon = Icon::Song,
                                  .recentFiles = m_services.recentFiles.All(),
                                  .openRecent = [&playback = m_services.playback](
                                                    const std::wstring& path) { playback.Open({path}); }},
                                 m_services.icons, m_services.errors));
}

void MainWindow::ToggleSettings()
{
    if (m_settingsPage)
    {
        PageHost().Child(nullptr);
        m_settingsPage.reset();
        m_floating->Show();
        // The color style may be another one.
        m_picture->Update();
    }
    else
    {
        // The settings need the title bar.
        ShowFullScreen(false);
        m_floating->Show();
        m_settingsPage = std::make_unique<mirrie::SettingsPage>(
            m_services, *m_commands,
            mirrie::SettingsPage::Actions{.close = WithSelf(&MainWindow::ToggleSettings),
                                          .changeLanguage = m_changeLanguage,
                                          .closeWindow = [weakSelf = get_weak()] {
                                              if (const auto self = weakSelf.get())
                                              {
                                                  self->Close();
                                              }
                                          }});
    }
    Arrange();
}

void MainWindow::WarnAboutFlashes()
{
    if (m_services.settings.Current().hasSeenFlashNotice)
    {
        return;
    }
    const mirrie::Texts& texts = mirrie::CurrentTexts();
    const auto dialog = slipway::BuildDialog(WindowSurface(), texts.flashNoticeTitle(),
                                             slipway::CreateText(texts.flashNotice(), L"FormTextStyle"));
    dialog.CloseButtonText(texts.understood());
    m_services.dialogs.Show(dialog, [&settings = m_services.settings](auto) {
        settings.Change([](mirrie::Settings& all) { all.hasSeenFlashNotice = true; });
    });
}

void MainWindow::AcceptFiles()
{
    using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
    using Windows::ApplicationModel::DataTransfer::StandardDataFormats;
    WindowSurface().DragOver([](auto&&, DragEventArgs const& args) {
        if (args.DataView().Contains(StandardDataFormats::StorageItems()))
        {
            args.AcceptedOperation(DataPackageOperation::Copy);
        }
    });
    WindowSurface().Drop([weakSelf = get_weak()](auto&&, DragEventArgs args) -> fire_and_forget {
        const auto self = weakSelf.get();
        if (!self || !args.DataView().Contains(StandardDataFormats::StorageItems()))
        {
            co_return;
        }
        mirrie::Services& services = self->m_services;
        try
        {
            std::vector<std::wstring> paths;
            for (Windows::Storage::IStorageItem const& item : co_await args.DataView().GetStorageItemsAsync())
            {
                paths.emplace_back(item.Path());
            }
            services.playback.Open(paths);
        }
        catch (...)
        {
            services.errors.ReportCurrentException(L"Dropped files");
        }
    });
}

void MainWindow::OpenFiles(mirrie::Placing placing)
{
    std::vector<std::wstring> endings{PlaylistEnding, OldPlaylistEnding};
    std::ranges::copy(mirrie::SongEndings(), std::back_inserter(endings));
    m_services.chooser.ChooseFiles(
        std::move(endings),
        [&playback = m_services.playback, placing](const auto& paths) { playback.Open(paths, placing); });
}

void MainWindow::OpenFolder()
{
    m_services.chooser.ChooseFolder(
        [&playback = m_services.playback](const auto& path) { playback.Open({path}); });
}

void MainWindow::SavePlaylist()
{
    m_services.chooser.ChooseSavePath(
        {.endings = {PlaylistEnding},
         .name = mirrie::CurrentTexts().playlist() + std::wstring{PlaylistEnding}},
        [&playback = m_services.playback](const auto& path) { playback.SaveQueue(path); });
}

MainWindow::Takeover MainWindow::HandOver(std::function<void()> arrived)
{
    m_isReplaced = true;
    m_frame->SkipAnimations(true);
    m_services.playback.Disconnect();
    m_services.picture.Disconnect();
    m_services.video.Disconnect();
    return {m_frame->Place(), std::move(arrived), m_settingsPage != nullptr};
}

void MainWindow::ComeToFront()
{
    m_frame->ComeToFront();
}

void MainWindow::Finish()
{
    m_services.errors.Guard(L"Glass", [&] { m_glass->Disconnect(); });
    m_focusMoved.revoke();
    m_settingsPage.reset();
    m_commands.reset();
    m_floating.reset();
    if (!m_isReplaced)
    {
        m_services.playback.Disconnect();
        m_services.picture.Disconnect();
        m_services.video.Disconnect();
    }
    m_mediaControls.reset();
    m_controls.reset();
    m_picture.reset();
    if (m_isReplaced)
    {
        return;
    }
    m_services.dialogs.Clear();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    m_services.errors.Guard(L"Window", [&] {
        // The next start should find the window as it was before.
        ShowFullScreen(false);
        m_services.settings.Change(
            [&](mirrie::Settings& settings) { settings.shared.window = m_frame->Position(); });
    });
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.errors.Guard(L"Update", [&] { m_services.updates.InstallAfterClosing(); });
    m_services.logger.Write(slipway::LogLevel::Info, L"Main window", L"Window closed");
}

bool MainWindow::IsFullScreen() const
{
    return AppWindow().Presenter().Kind() == Microsoft::UI::Windowing::AppWindowPresenterKind::FullScreen;
}

void MainWindow::ShowFullScreen(bool isFull)
{
    using Microsoft::UI::Windowing::AppWindowPresenterKind;
    if (isFull != IsFullScreen())
    {
        const Visibility visibility = isFull ? Visibility::Collapsed : Visibility::Visible;
        TitleBarView().Visibility(visibility);
        TitlePlate().Visibility(visibility);
        AppWindow().SetPresenter(isFull ? AppWindowPresenterKind::FullScreen
                                        : AppWindowPresenterKind::Overlapped);
    }
}

} // namespace winrt::Mirrie::implementation
