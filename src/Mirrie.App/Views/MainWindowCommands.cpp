#include "pch.h"
#include "Views/MainWindow.xaml.h"

#include "Language/Texts.h"
#include "Slipway/Controls/CommandSearch.h"
#include "Themes/Icons.h"

// What the window can do: its commands with their shortcuts, and the menu that shows them.
namespace winrt::Mirrie::implementation
{

namespace Icon = mirrie::Icon;
using namespace Microsoft::UI::Xaml;
using Windows::System::VirtualKey;
using Windows::System::VirtualKeyModifiers;

namespace
{

constexpr double SecondsPerJump = 5;
constexpr double VolumeStep = 0.05;
constexpr float TripStep = 0.1f;

} // namespace

void MainWindow::AddCommand(const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                            CommandOptions options, std::function<void(MainWindow& self)> execute)
{
    m_commands->Add({.id = slipway::CommandName{id},
                     .name = name,
                     .shortcut = std::move(options.shortcut),
                     .canExecute = [&playback = m_services.playback,
                                    needsSong = options.needsSong] { return !needsSong || playback.Song(); },
                     .execute =
                         [weakSelf = get_weak(), execute = std::move(execute)] {
                             if (const auto self = weakSelf.get())
                             {
                                 execute(*self);
                             }
                         },
                     .isChecked = [] { return false; },
                     .icon = icon},
                    options.button);
}

void MainWindow::AddCommands()
{
    m_commands = std::make_unique<slipway::WindowCommands>(WindowSurface(), m_services.shortcuts,
                                                           m_services.icons, m_services.errors);
    const mirrie::Texts& texts = mirrie::CurrentTexts();
    const slipway::Texts& common = slipway::CurrentTexts();
    AddCommand(L"menu", texts.menu(), Icon::More,
               {.shortcut = slipway::Shortcut{VirtualKey::F10}, .button = MenuButton()},
               [](MainWindow& self) { self.ShowMenu(); });
    AddCommand(L"open", texts.open(), Icon::Open,
               {.shortcut = slipway::Shortcut{VirtualKey::O, VirtualKeyModifiers::Control}},
               [](MainWindow& self) { self.OpenFiles(mirrie::Placing::Replace); });
    AddCommand(L"openFolder", texts.openFolder(), Icon::Folder,
               {.shortcut = slipway::Shortcut{VirtualKey::O,
                                              VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift}},
               [](MainWindow& self) { self.OpenFolder(); });
    AddPlaybackCommands();
    AddPictureCommands();
    AddCommand(L"commandSearch", common.commandSearch(), Icon::Search,
               {.shortcut = slipway::Shortcut{VirtualKey::P,
                                              VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift}},
               [](MainWindow& self) { self.SearchCommands(); });
    AddCommand(L"settings", common.settings(), Icon::Settings, {.button = SettingsButton()},
               [](MainWindow& self) { self.ToggleSettings(); });
    m_focusMoved = Input::FocusManager::GotFocus(
        auto_revoke, m_services.errors.Handler(get_weak(), L"Keys", [](MainWindow& self, auto&&, auto&&) {
            self.LimitPlainKeys();
        }));
}

void MainWindow::AddPlaybackCommands()
{
    const mirrie::Texts& texts = mirrie::CurrentTexts();
    const auto add = [this](const wchar_t* id, const wchar_t* name, slipway::IconName icon, VirtualKey key,
                            std::function<void(mirrie::PlaybackViewModel & playback)> execute) {
        AddCommand(id, name, icon, {.shortcut = slipway::Shortcut{key}, .needsSong = true},
                   [execute = std::move(execute)](MainWindow& self) { execute(self.m_services.playback); });
    };
    using Playback = mirrie::PlaybackViewModel;
    add(L"play", texts.play(), Icon::Play, VirtualKey::Space,
        [](Playback& playback) { playback.TogglePlaying(); });
    add(L"toStart", texts.toStart(), Icon::ToStart, VirtualKey::Home,
        [](Playback& playback) { playback.JumpTo(0); });
    add(L"back", texts.back(), Icon::Back, VirtualKey::Left,
        [](Playback& playback) { playback.JumpBy(-SecondsPerJump); });
    add(L"forward", texts.forward(), Icon::Forward, VirtualKey::Right,
        [](Playback& playback) { playback.JumpBy(SecondsPerJump); });
    AddCommand(
        L"nextSong", texts.nextSong(), Icon::NextSong,
        {.shortcut = slipway::Shortcut{VirtualKey::N}, .needsSong = true, .button = m_controls->NextButton()},
        [](MainWindow& self) { self.m_services.playback.PlayNext(); });
    AddCommand(L"previousSong", texts.previousSong(), Icon::PreviousSong,
               {.shortcut = slipway::Shortcut{VirtualKey::P},
                .needsSong = true,
                .button = m_controls->PreviousButton()},
               [](MainWindow& self) { self.m_services.playback.PlayPrevious(); });
    AddCommand(L"shuffle", texts.shuffle(), Icon::Shuffle, {}, [](MainWindow& self) {
        self.m_services.playback.SetShuffled(!self.m_services.playback.Queue().IsShuffled());
    });
    AddCommand(L"repeat", texts.changeRepeat(), Icon::Repeat, {},
               [](MainWindow& self) { self.m_services.playback.ChangeRepeat(); });
    add(L"louder", texts.louder(), Icon::Volume, VirtualKey::Up,
        [](Playback& playback) { playback.SetVolume(playback.Volume() + VolumeStep); });
    add(L"quieter", texts.quieter(), Icon::Volume, VirtualKey::Down,
        [](Playback& playback) { playback.SetVolume(playback.Volume() - VolumeStep); });
}

void MainWindow::AddPictureCommands()
{
    const mirrie::Texts& texts = mirrie::CurrentTexts();
    AddCommand(L"nextStyle", texts.nextStyle(), Icon::Style,
               {.shortcut = slipway::Shortcut{VirtualKey::S}, .needsSong = true},
               [](MainWindow& self) { self.m_services.picture.ShowNextStyle(); });
    AddCommand(
        L"newVariation", texts.newVariation(), Icon::Dice,
        {.shortcut = slipway::Shortcut{VirtualKey::D}, .needsSong = true, .button = m_controls->DiceButton()},
        [](MainWindow& self) { self.m_services.picture.RollVariation(); });
    AddCommand(L"rememberVariation", texts.rememberVariation(), Icon::Remember,
               {.shortcut = slipway::Shortcut{VirtualKey::M}, .needsSong = true},
               [](MainWindow& self) { self.m_services.picture.Remember(); });
    AddCommand(L"moreTrip", texts.moreTrip(), Icon::Trip,
               {.shortcut = slipway::Shortcut{VirtualKey::T}, .needsSong = true},
               [](MainWindow& self) { self.m_services.picture.ChangeTrip(TripStep); });
    AddCommand(L"lessTrip", texts.lessTrip(), Icon::Trip,
               {.shortcut = slipway::Shortcut{VirtualKey::T, VirtualKeyModifiers::Shift}, .needsSong = true},
               [](MainWindow& self) { self.m_services.picture.ChangeTrip(-TripStep); });
    AddCommand(L"recordVideo", texts.recordVideo(), Icon::Record,
               {.shortcut = slipway::Shortcut{VirtualKey::R},
                .needsSong = true,
                .button = m_controls->RecordButton()},
               [](MainWindow& self) { self.m_services.video.Toggle(self.m_services.playback.Name()); });
    AddCommand(L"fullScreen", texts.fullScreen(), Icon::FullScreen,
               {.shortcut = slipway::Shortcut{VirtualKey::F11}, .button = m_controls->FullScreenButton()},
               [](MainWindow& self) { self.ShowFullScreen(!self.IsFullScreen()); });
    WindowSurface().KeyDown(m_services.errors.Handler(
        get_weak(), L"Full screen", [](MainWindow& self, auto&&, Input::KeyRoutedEventArgs const& args) {
            if (args.Key() == VirtualKey::Escape && self.IsFullScreen())
            {
                self.ShowFullScreen(false);
                args.Handled(true);
            }
        }));
}

void MainWindow::ShowMenu()
{
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    for (const slipway::Command& command : m_commands->All())
    {
        if (*command.id == slipway::CommandName{L"menu"})
        {
            continue;
        }
        menu.Add(command);
        if (*command.id == slipway::CommandName{L"openFolder"})
        {
            std::vector<slipway::Command> files;
            for (const std::wstring& path : m_services.recentFiles.All())
            {
                files.push_back(
                    {.name = path,
                     .canExecute = [] { return true; },
                     .execute = [&playback = m_services.playback, path] { playback.Open({path}); },
                     .isChecked = [] { return false; }});
            }
            if (!files.empty())
            {
                menu.AddOptions(mirrie::CurrentTexts().recentFiles(), Icon::Recent, {files});
            }
            menu.AddSeparator();
        }
        else if (*command.id == slipway::CommandName{L"quieter"} ||
                 *command.id == slipway::CommandName{L"fullScreen"})
        {
            menu.AddSeparator();
        }
    }
    menu.Show(MenuButton(), std::nullopt);
}

void MainWindow::SearchCommands()
{
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    std::vector<slipway::Command> commands = m_commands->All();
    std::erase_if(commands, [](const slipway::Command& command) {
        return *command.id == slipway::CommandName{L"commandSearch"} ||
               *command.id == slipway::CommandName{L"menu"};
    });
    slipway::ShowCommandSearch(WindowSurface(), std::move(commands), m_services.dialogs, m_services.icons,
                               m_services.errors);
}

void MainWindow::LimitPlainKeys()
{
    const XamlRoot root = WindowSurface().XamlRoot();
    const auto focused = root ? Input::FocusManager::GetFocusedElement(root) : nullptr;
    const bool isInControl = focused && focused.try_as<Controls::Control>() &&
                             focused.as<UIElement>().FocusState() == FocusState::Keyboard;
    const bool isFree = !m_settingsPage && !m_services.dialogs.IsShowing() && !isInControl;
    for (Input::KeyboardAccelerator const& accelerator : WindowSurface().KeyboardAccelerators())
    {
        const bool isPlain = (accelerator.Modifiers() == VirtualKeyModifiers::None ||
                              accelerator.Modifiers() == VirtualKeyModifiers::Shift) &&
                             accelerator.Key() < VirtualKey::F1;
        accelerator.IsEnabled(!isPlain || isFree);
    }
}

} // namespace winrt::Mirrie::implementation
