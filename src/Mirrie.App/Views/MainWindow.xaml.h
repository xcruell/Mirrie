#pragma once

#include <winrt/Slipway.h>

#include "MainWindow.g.h"

#include "Composition/Services.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Themes/DesktopGlass.h"
#include "Slipway/Window/WindowFrame.h"
#include "Views/ControlBar.h"
#include "Views/FloatingControls.h"
#include "Views/MediaControls.h"
#include "Views/PictureView.h"
#include "Views/SettingsPage.h"

namespace winrt::Mirrie::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    // What a new window needs to take the place of this one.
    struct Takeover
    {
        slipway::WindowPlace place;
        std::function<void()> arrived;
        bool isShowingSettings{};
    };

    MainWindow(mirrie::Services& services, std::function<void()> changeLanguage,
               std::optional<Takeover> takeover);

    void InitializeComponent();

    [[nodiscard]] Takeover HandOver(std::function<void()> arrived);
    void ComeToFront();

private:
    void ConnectWindow();
    void ConnectPicture();
    void AcceptFiles();
    // Drops everything that belongs to the window, and saves the settings if it is the last one.
    void Finish();
    // Runs action with this window, as long as it exists.
    [[nodiscard]] std::function<void()> WithSelf(void (MainWindow::*action)());

    struct CommandOptions
    {
        std::optional<slipway::Shortcut> shortcut;
        bool needsSong{};
        Microsoft::UI::Xaml::Controls::Button button{nullptr};
    };
    void AddCommand(const wchar_t* id, const wchar_t* name, slipway::IconName icon, CommandOptions options,
                    std::function<void(MainWindow& self)> execute);
    void AddCommands();
    void AddPlaybackCommands();
    void AddPictureCommands();
    void ShowMenu();
    void SearchCommands();
    void ToggleSettings();
    // Shows the picture, the start page or the settings, whatever belongs there.
    void Arrange();
    void SongChanged();
    // The title and the cover of the song are known.
    void InfoChanged();
    void QueueChanged();
    void ShowTitle();
    void WarnAboutFlashes();
    void OpenFiles(mirrie::Placing placing);
    void OpenFolder();
    void SavePlaylist();
    [[nodiscard]] bool IsFullScreen() const;
    void ShowFullScreen(bool isFull);
    // Keys such as the space bar belong to whatever has the focus in a dialog or on a page.
    void LimitPlainKeys();

    mirrie::Services& m_services;
    std::function<void()> m_changeLanguage;
    std::optional<Takeover> m_takeover;
    bool m_isReplaced{};
    std::unique_ptr<slipway::WindowFrame> m_frame;
    com_ptr<slipway::DesktopGlass> m_glass;
    std::unique_ptr<slipway::WindowCommands> m_commands;
    std::unique_ptr<mirrie::PictureView> m_picture;
    std::unique_ptr<mirrie::ControlBar> m_controls;
    std::unique_ptr<mirrie::FloatingControls> m_floating;
    std::unique_ptr<mirrie::MediaControls> m_mediaControls;
    // Only while the settings are visible.
    std::unique_ptr<mirrie::SettingsPage> m_settingsPage;
    Microsoft::UI::Xaml::Input::FocusManager::GotFocus_revoker m_focusMoved;
};

} // namespace winrt::Mirrie::implementation
