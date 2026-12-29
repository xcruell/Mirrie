#pragma once

#include "Composition/UserSettings.h"
#include "Slipway.Core/Platform/FileTypeRegistration.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway.Core/Platform/PlatformCapabilities.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Files/FileChooser.h"
#include "Slipway.Core/Themes/DesktopWallpaper.h"
#include "Slipway.Core/Updates/UpdateService.h"
#include "Slipway/Commands/CustomShortcuts.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Composition/LanguageChange.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/CollapsibleSections.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/Notices.h"
#include "Slipway/Controls/PagePlace.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Slipway/Themes/BackgroundImage.h"
#include "Slipway/Themes/IconProvider.h"
#include "Slipway/Themes/ThemeService.h"
#include "Slipway/Updates/UpdateViewModel.h"
#include "ViewModels/PictureViewModel.h"
#include "ViewModels/PlaybackViewModel.h"
#include "ViewModels/VideoRecording.h"

namespace mirrie
{

// What Windows can offer Mirrie for, in the present language.
[[nodiscard]] std::vector<slipway::FileType> OfferedFiles();

// Everything that lives as long as the program, in the order of the dependencies.
struct Services
{
    slipway::PlatformCapabilities platform{slipway::PlatformCapabilities::Detect()};
    slipway::Logger logger{slipway::LogDirectory(Identity), Identity};
    slipway::ErrorReporter errors{logger, Identity};
    slipway::ShellThread shellThread{[this] { errors.ReportCurrentException(L"Windows shell"); }};
    slipway::DesktopWallpaper wallpaper{shellThread};
    // Only for updates. Mirrie never changes music files.
    slipway::ShellThread operationThread{[this] { errors.ReportCurrentException(L"File operation"); }};
    slipway::FileOperationService files{operationThread, slipway::WindowsDialogs::Show};
    slipway::ShellThread internetThread{[this] { errors.ReportCurrentException(L"Internet"); }};
    UserSettings settings{SettingsStore{}, errors};
    slipway::CustomShortcuts shortcuts{settings};
    slipway::RecentFiles recentFiles{settings};
    slipway::LanguageChange languageChange{settings, errors};
    slipway::ThemeService themes{settings, errors};
    winrt::com_ptr<slipway::BackgroundImage> background{
        winrt::make_self<slipway::BackgroundImage>(settings, errors)};
    slipway::IconProvider icons;
    slipway::DialogQueue dialogs{errors};
    slipway::FileChooser chooser{settings, files, icons, dialogs, errors};
    slipway::Notices notices{errors};
    slipway::WheelScrolling scrolling{settings, errors};
    slipway::CollapsibleSections sections{settings, errors};
    slipway::PagePlace settingsPlace;
    slipway::UpdateService updateService{Identity, internetThread, files, slipway::UpdateDirectory(Identity)};
    slipway::UpdateViewModel updates{Identity, slipway::VersionNumber::Parse(Version).value(), updateService,
                                     errors};
    PictureViewModel picture{settings, themes, errors};
    // Its threads use the logger and the errors.
    PlaybackViewModel playback{settings, recentFiles, notices, logger, errors};
    VideoRecording video{settings, files, notices, errors};
};

} // namespace mirrie
