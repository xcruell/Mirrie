#include "pch.h"
#include "ViewModels/SongLibrary.h"

#include "Slipway/Composition/UiThread.h"

namespace mirrie
{

SongLibrary::SongLibrary(slipway::ErrorReporter& errors)
    : m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_thread{[&errors] { errors.ReportCurrentException(L"Songs"); }}
{
}

SongLibrary::~SongLibrary()
{
    m_stop.request_stop();
}

void SongLibrary::Answer(std::function<void()> answer) const
{
    slipway::PostToUiThread(
        m_dispatcher, [exists = std::weak_ptr{m_exists}, &errors = m_errors, answer = std::move(answer)] {
            if (exists.lock())
            {
                errors.Guard(L"Songs", answer);
            }
        });
}

void SongLibrary::Find(std::vector<std::filesystem::path> paths,
                       std::function<void(const FoundSongs& found)> found)
{
    m_thread.Post([this, paths = std::move(paths), found = std::move(found)] {
        Answer([songs = FindSongs(paths, m_stop.get_token()), found] { found(songs); });
    });
}

void SongLibrary::ReadInfo(std::filesystem::path song,
                           std::function<void(std::shared_ptr<const TrackInfo> info)> read)
{
    m_thread.Post([this, song = std::move(song), read = std::move(read)] {
        Answer([info = std::make_shared<const TrackInfo>(ReadTrackInfo(song)), read] { read(info); });
    });
}

void SongLibrary::Save(std::vector<std::filesystem::path> songs, std::filesystem::path playlist,
                       std::function<void(const slipway::FileError& error)> failed)
{
    m_thread.Post(
        [this, songs = std::move(songs), playlist = std::move(playlist), failed = std::move(failed)] {
            if (const std::optional<slipway::FileError> error = SavePlaylist(songs, playlist))
            {
                Answer([error = *error, failed] { failed(error); });
            }
        });
}

} // namespace mirrie
