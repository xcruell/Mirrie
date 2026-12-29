#pragma once

#include "Composition/Services.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/Slipway.TopicsPage.xaml.h"

namespace mirrie
{

// The settings of Mirrie and those that every program has. Exists as long as it is visible.
class SettingsPage
{
public:
    struct Actions
    {
        std::function<void()> close;
        std::function<void()> changeLanguage;
        std::function<void()> closeWindow;
    };

    SettingsPage(Services& services, const slipway::WindowCommands& commands, Actions actions);
    ~SettingsPage();
    SettingsPage(const SettingsPage&) = delete;
    SettingsPage& operator=(const SettingsPage&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // The user has just changed the language there.
    void OpenLanguage();

private:
    using TopicsPage = winrt::Slipway::implementation::TopicsPage;

    void ShowPicture();
    void AddChangesCard();
    void AddColorsCard();
    void AddImagesCard();
    void AddVideoCard();
    void AddEffectsCard();
    void AddFlashCard();
    void AskToTurnOffGuard();
    void ShowPlayback();
    void ShowAppearance();
    void ShowKeys();
    void ShowAbout();

    Services& m_services;
    const slipway::WindowCommands& m_commands;
    Actions m_actions;
    winrt::com_ptr<TopicsPage> m_page;
    TopicsPage::Topic m_language{nullptr};
    winrt::event_token m_updatesChanged;
};

} // namespace mirrie
