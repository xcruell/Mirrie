#pragma once

#include "Composition/UserSettings.h"
#include "Playback/PlayQueue.h"
#include "Player.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/SongLibrary.h"

namespace mirrie
{

enum class Placing
{
    // Instead of everything in the queue, and plays at once.
    Replace,
    AtTheEnd,
};

// The songs and their playback, as the window sees them.
class PlaybackViewModel
{
public:
    PlaybackViewModel(UserSettings& settings, slipway::RecentFiles& recentFiles, slipway::Notices& notices,
                      slipway::Logger& logger, slipway::ErrorReporter& errors);
    PlaybackViewModel(const PlaybackViewModel&) = delete;
    PlaybackViewModel& operator=(const PlaybackViewModel&) = delete;

    struct Listeners
    {
        // Another song can be heard.
        std::function<void()> songChanged;
        // The title, the artist and the cover of the present song are known.
        std::function<void()> infoChanged;
        std::function<void()> queueChanged;
        // The music starts or stops, or gets louder.
        std::function<void()> stateChanged;
    };
    void Connect(Listeners listeners);
    void Disconnect();

    // Files, folders and playlists.
    void Open(const std::vector<std::wstring>& paths, Placing placing = Placing::Replace);
    // From another program, which may tell of each file by itself.
    void OpenFromOutside(const std::vector<std::wstring>& paths);

    [[nodiscard]] const PlayQueue& Queue() const noexcept;
    void Play(int64_t id);
    [[nodiscard]] bool CanPlayNext() const noexcept;
    void PlayNext();
    // Also leads to the start of the present song if that is far enough away.
    void PlayPrevious();
    void Remove(int64_t id);
    void Arrange(const std::vector<int64_t>& ids);
    void SetShuffled(bool isShuffled);
    // From not at all to all songs and to the present one.
    void ChangeRepeat();
    void SaveQueue(const std::wstring& playlist);

    // Null before the first song.
    [[nodiscard]] const OpenedSong* Song() const noexcept;
    // Of the file, without its ending.
    [[nodiscard]] std::wstring Name() const;
    // As the song itself says it, or the name of the file.
    [[nodiscard]] std::wstring Title() const;
    // Null until it is known.
    [[nodiscard]] const std::shared_ptr<const TrackInfo>& Info() const noexcept;

    [[nodiscard]] bool IsPlaying() const noexcept;
    void TogglePlaying();
    // What is audible now, in seconds.
    [[nodiscard]] double Position();
    void JumpTo(double seconds);
    void JumpBy(double seconds);

    [[nodiscard]] double Volume() const noexcept;
    void SetVolume(double volume);

    // For the pictures.
    [[nodiscard]] const Player& Source() const noexcept;

private:
    // Until the player has got there, or cannot.
    struct Jump
    {
        double seconds;
        std::chrono::steady_clock::time_point until;
    };

    [[nodiscard]] Player::Events CreateEvents();
    void SongMayHaveChanged();
    void Take(const FoundSongs& found, Placing placing);
    void Skip(const slipway::FileError& error, int64_t id);
    // Tells the player what comes after the present song.
    void PlanNext();
    void QueueChanged();
    void OutputChanged(const slipway::OutputChange& change);

    UserSettings& m_settings;
    slipway::RecentFiles& m_recentFiles;
    slipway::Notices& m_notices;
    slipway::Logger& m_logger;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    Listeners m_listeners;
    PlayQueue m_queue;
    std::shared_ptr<const OpenedSong> m_song;
    std::shared_ptr<const TrackInfo> m_info;
    std::optional<Jump> m_jump;
    // In the queue. Until the player has opened it, or cannot.
    std::optional<int64_t> m_opening;
    // Since the last one that could be read.
    int m_unreadable{};
    std::chrono::steady_clock::time_point m_lastFromOutside{};
    SongLibrary m_library;
    // Its threads end first.
    Player m_player;
};

} // namespace mirrie
