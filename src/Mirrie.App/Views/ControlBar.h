#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PictureViewModel.h"
#include "ViewModels/PlaybackViewModel.h"
#include "Views/QueuePanel.h"

namespace mirrie
{

// The bar on the picture: playing, the place in the song, how the picture looks, and the queue.
class ControlBar
{
public:
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;

    ControlBar(PlaybackViewModel& playback, PictureViewModel& picture, slipway::IconProvider& icons,
               slipway::ErrorReporter& errors, QueuePanel::Actions queueActions);
    ~ControlBar();
    ControlBar(const ControlBar&) = delete;
    ControlBar& operator=(const ControlBar&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // For the commands that belong to them.
    [[nodiscard]] const Button& PreviousButton() const noexcept;
    [[nodiscard]] const Button& NextButton() const noexcept;
    [[nodiscard]] const Button& DiceButton() const noexcept;
    [[nodiscard]] const Button& FullScreenButton() const noexcept;
    [[nodiscard]] const Button& RecordButton() const noexcept;
    // Something about the song, the volume or the picture has changed.
    void Update();
    // After the command has got its button.
    void ShowRecording(bool isRecording);
    void UpdateQueue();

private:
    using Slider = winrt::Microsoft::UI::Xaml::Controls::Slider;

    void CreatePlay();
    void CreatePlace();
    void CreatePanels(QueuePanel::Actions queueActions);
    void FitInto(double width) const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::StackPanel CreateSmallSlider(
        Slider const& slider, winrt::Microsoft::UI::Xaml::Controls::Image const& icon, const wchar_t* name,
        const wchar_t* hint, std::function<void(double value)> changed);
    void ShowTime();

    PlaybackViewModel& m_playback;
    PictureViewModel& m_picture;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Border m_bar;
    Button m_previous;
    Button m_play;
    winrt::Microsoft::UI::Xaml::Controls::Image m_playIcon{nullptr};
    Button m_next;
    Slider m_place;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_time{nullptr};
    Button m_style{nullptr};
    Button m_dice;
    Button m_variations{nullptr};
    Slider m_trip;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_tripPanel{nullptr};
    Slider m_volume;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_volumePanel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Image m_volumeIcon{nullptr};
    Button m_queue{nullptr};
    // Only while it is open.
    std::unique_ptr<QueuePanel> m_queuePanel;
    // The window may close while the panel is open.
    winrt::Microsoft::UI::Xaml::Controls::Primitives::FlyoutBase::Closed_revoker m_queueClosed;
    Button m_record;
    Button m_fullScreen;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{nullptr};
    // While the sliders show what has changed elsewhere.
    bool m_isUpdating{};
};

} // namespace mirrie
