#pragma once

#include "App.xaml.g.h"

#include "Composition/Services.h"
#include "Slipway.Core/Platform/SingleInstance.h"
#include "Views/MainWindow.xaml.h"

namespace winrt::Mirrie::implementation
{

struct App : AppT<App>
{
    App();

    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

private:
    // False if the program ends right away.
    [[nodiscard]] bool Start();
    void OpenWindow(std::optional<MainWindow::Takeover> takeover);
    void ChangeLanguage();

    // Empty while this version installs itself.
    std::optional<slipway::SingleInstance> m_instance;
    // Outlives the window.
    std::unique_ptr<mirrie::Services> m_services;
    com_ptr<MainWindow> m_window;
};

} // namespace winrt::Mirrie::implementation
