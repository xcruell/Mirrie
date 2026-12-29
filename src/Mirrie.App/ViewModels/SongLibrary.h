#pragma once

#include "Playback/PlaylistFile.h"
#include "Playback/SongFiles.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "TrackInfo.h"

namespace mirrie
{

// Looks at folders, playlists and songs without holding up the window, one after the other. The answers
// arrive on the UI thread, as long as this object exists.
class SongLibrary
{
public:
    explicit SongLibrary(slipway::ErrorReporter& errors);
    ~SongLibrary();
    SongLibrary(const SongLibrary&) = delete;
    SongLibrary& operator=(const SongLibrary&) = delete;

    void Find(std::vector<std::filesystem::path> paths, std::function<void(const FoundSongs& found)> found);
    void ReadInfo(std::filesystem::path song,
                  std::function<void(std::shared_ptr<const TrackInfo> info)> read);
    void Save(std::vector<std::filesystem::path> songs, std::filesystem::path playlist,
              std::function<void(const slipway::FileError& error)> failed);

private:
    void Answer(std::function<void()> answer) const;

    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::shared_ptr<bool> m_exists{std::make_shared<bool>(true)};
    std::stop_source m_stop;
    // Ends first.
    slipway::ShellThread m_thread;
};

} // namespace mirrie
