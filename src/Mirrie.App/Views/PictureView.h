#pragma once

#include "ViewModels/PictureViewModel.h"
#include "ViewModels/PlaybackViewModel.h"
#include "ViewModels/VideoRecording.h"

namespace mirrie
{

// The picture in the window. Tells the drawing thread where and how large it is, and whether somebody can see
// it.
class PictureView
{
public:
    PictureView(const PlaybackViewModel& playback, const PictureViewModel& picture, VideoRecording& video,
                slipway::Logger& logger, slipway::ErrorReporter& errors);
    ~PictureView();
    PictureView(const PictureView&) = delete;
    PictureView& operator=(const PictureView&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Show(bool isShown);
    [[nodiscard]] Variation Shown() const;
    // Without a file, the recording ends.
    void Record(std::filesystem::path file);
    // After a change of the music or the options.
    void Update();

private:
    void Place();
    void TellVisibility();

    const PictureViewModel& m_picture;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::SwapChainPanel m_panel;
    winrt::Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_rootChanged;
    winrt::Microsoft::UI::Xaml::FrameworkElement::Loaded_revoker m_loaded;
    winrt::Microsoft::UI::Xaml::FrameworkElement::SizeChanged_revoker m_sizeChanged;
    winrt::Microsoft::UI::Xaml::Controls::SwapChainPanel::CompositionScaleChanged_revoker m_scaleChanged;
    bool m_isShown{};
    PictureThread m_thread;
};

} // namespace mirrie
