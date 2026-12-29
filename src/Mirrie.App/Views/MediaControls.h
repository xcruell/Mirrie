#pragma once

#include <winrt/Windows.Media.h>

#include "ViewModels/PlaybackViewModel.h"

namespace mirrie
{

// The media keys of keyboards and headphones, and what Windows shows about the song when the volume changes.
class MediaControls
{
public:
    MediaControls(HWND window, PlaybackViewModel& playback, slipway::ErrorReporter& errors);
    ~MediaControls();
    MediaControls(const MediaControls&) = delete;
    MediaControls& operator=(const MediaControls&) = delete;

    // The music has started or stopped, or the queue has changed.
    void Update();
    // Another song, or more is known about it.
    void ShowSong();

private:
    void Execute(winrt::Windows::Media::SystemMediaTransportControlsButton button);

    PlaybackViewModel& m_playback;
    slipway::ErrorReporter& m_errors;
    winrt::Windows::Media::SystemMediaTransportControls m_controls{nullptr};
    winrt::Windows::Media::SystemMediaTransportControls::ButtonPressed_revoker m_pressed;
    // Presses arrive on another thread, and may still be on their way when this object is gone.
    std::shared_ptr<bool> m_exists{std::make_shared<bool>(true)};
};

} // namespace mirrie
