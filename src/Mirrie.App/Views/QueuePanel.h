#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PlaybackViewModel.h"

namespace mirrie
{

// The songs of the queue: which one plays, in what order, and how it goes on. Dragging arranges them.
class QueuePanel
{
public:
    struct Actions
    {
        std::function<void()> addSongs;
        std::function<void()> savePlaylist;
    };

    QueuePanel(PlaybackViewModel& playback, slipway::IconProvider& icons, slipway::ErrorReporter& errors,
               Actions actions);
    QueuePanel(const QueuePanel&) = delete;
    QueuePanel& operator=(const QueuePanel&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // After a change of the queue.
    void Update();

private:
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;
    using ToggleButton = winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateHeader(Actions actions);
    void CreateList();
    void ShowSongs();
    void Fill(winrt::Microsoft::UI::Xaml::Controls::ContainerContentChangingEventArgs const& args);
    void Mark(winrt::Microsoft::UI::Xaml::Controls::Primitives::SelectorItem const& row, int64_t id) const;
    void TakeOrder();

    PlaybackViewModel& m_playback;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_panel;
    winrt::Microsoft::UI::Xaml::Controls::ListView m_list;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_name{nullptr};
    ToggleButton m_shuffle;
    Button m_repeat;
    winrt::Microsoft::UI::Xaml::Controls::Image m_repeatIcon{nullptr};
    // What the list shows, from top to bottom.
    std::vector<int64_t> m_shown;
};

} // namespace mirrie
