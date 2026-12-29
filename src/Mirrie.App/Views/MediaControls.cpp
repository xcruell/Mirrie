#include "pch.h"
#include "Views/MediaControls.h"

#include <systemmediatransportcontrolsinterop.h>

#include <winrt/Windows.Storage.Streams.h>

#include "Slipway/Composition/UiThread.h"
#include "Slipway/Themes/PictureBitmap.h"

namespace mirrie
{

using namespace winrt::Windows::Media;
namespace Streams = winrt::Windows::Storage::Streams;

namespace
{

constexpr const wchar_t* ErrorContext = L"Media keys";

SystemMediaTransportControls ControlsOf(HWND window)
{
    const auto factory =
        winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
    SystemMediaTransportControls controls{nullptr};
    winrt::check_hresult(factory->GetForWindow(window, winrt::guid_of<SystemMediaTransportControls>(),
                                               winrt::put_abi(controls)));
    return controls;
}

Streams::RandomAccessStreamReference CreatePicture(const std::vector<char>& file)
{
    return file.empty() ? nullptr
                        : Streams::RandomAccessStreamReference::CreateFromStream(slipway::StreamOf(file));
}

} // namespace

MediaControls::MediaControls(HWND window, PlaybackViewModel& playback, slipway::ErrorReporter& errors)
    : m_playback{playback}, m_errors{errors}, m_controls{ControlsOf(window)}
{
    m_controls.IsPlayEnabled(true);
    m_controls.IsPauseEnabled(true);
    m_pressed = m_controls.ButtonPressed(
        winrt::auto_revoke,
        [this, dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread(),
         exists = std::weak_ptr{m_exists}](auto&&,
                                           SystemMediaTransportControlsButtonPressedEventArgs const& args) {
            slipway::PostToUiThread(dispatcher, [this, exists, button = args.Button()] {
                if (exists.lock())
                {
                    m_errors.Guard(ErrorContext, [&] { Execute(button); });
                }
            });
        });
    ShowSong();
    Update();
}

MediaControls::~MediaControls()
{
    m_pressed.revoke();
    m_controls.IsEnabled(false);
}

void MediaControls::Execute(SystemMediaTransportControlsButton button)
{
    using enum SystemMediaTransportControlsButton;
    if (button == Next)
    {
        m_playback.PlayNext();
    }
    else if (button == Previous)
    {
        m_playback.PlayPrevious();
    }
    else if (m_playback.Song() && m_playback.IsPlaying() != (button == Play))
    {
        m_playback.TogglePlaying();
    }
}

void MediaControls::Update()
{
    const bool hasSong = m_playback.Song() != nullptr;
    m_controls.IsEnabled(hasSong);
    m_controls.IsNextEnabled(m_playback.CanPlayNext());
    m_controls.IsPreviousEnabled(hasSong);
    m_controls.PlaybackStatus(!hasSong                 ? MediaPlaybackStatus::Closed
                              : m_playback.IsPlaying() ? MediaPlaybackStatus::Playing
                                                       : MediaPlaybackStatus::Paused);
}

void MediaControls::ShowSong()
{
    if (!m_playback.Song())
    {
        return;
    }
    const std::shared_ptr<const TrackInfo>& info = m_playback.Info();
    const auto display = m_controls.DisplayUpdater();
    display.Type(MediaPlaybackType::Music);
    display.MusicProperties().Title(info && !info->title.empty() ? info->title : m_playback.Name());
    display.MusicProperties().Artist(info ? info->artist : std::wstring{});
    display.Thumbnail(info ? CreatePicture(info->coverFile) : nullptr);
    display.Update();
}

} // namespace mirrie
