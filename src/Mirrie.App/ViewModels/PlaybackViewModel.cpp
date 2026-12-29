#include "pch.h"
#include "ViewModels/PlaybackViewModel.h"

#include <random>

#include "Language/Texts.h"
#include "Slipway.Core/Platform/PerformanceCounter.h"
#include "Slipway/Composition/UiThread.h"

namespace mirrie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Playback";
constexpr std::chrono::milliseconds LongestJump{600};
constexpr double JumpAccuracy = 0.5;
// Windows starts the program once for each selected file.
constexpr std::chrono::milliseconds OneSelection{1000};
constexpr double SecondsToGoBack = 3;

} // namespace

PlaybackViewModel::PlaybackViewModel(UserSettings& settings, slipway::RecentFiles& recentFiles,
                                     slipway::Notices& notices, slipway::Logger& logger,
                                     slipway::ErrorReporter& errors)
    : m_settings{settings}, m_recentFiles{recentFiles}, m_notices{notices}, m_logger{logger},
      m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_library{errors}, m_player{CreateEvents()}
{
    Disconnect();
    m_queue.SetRepeat(settings.Current().repeat);
    m_player.SetVolume(static_cast<float>(Volume()));
}

Player::Events PlaybackViewModel::CreateEvents()
{
    // This object outlives the threads, and the dispatcher ends before it.
    const auto onUiThread = [this](std::function<void()> action) {
        slipway::PostToUiThread(m_dispatcher,
                                [this, action = std::move(action)] { m_errors.Guard(ErrorContext, action); });
    };
    return {
        .changed = [this, onUiThread] { onUiThread([this] { SongMayHaveChanged(); }); },
        .unreadable =
            [this, onUiThread](const slipway::FileError& error, const SongFile& file) {
                onUiThread([this, error, id = file.entry] { Skip(error, id); });
            },
        .analyzed =
            [this](const std::wstring& text) { m_logger.Write(slipway::LogLevel::Info, L"Analysis", text); },
        .outputChanged =
            [this, onUiThread](const slipway::OutputChange& change) {
                onUiThread([this, change] { OutputChanged(change); });
            },
        .failed = [this] { m_errors.ReportCurrentException(L"Sound"); }};
}

void PlaybackViewModel::Connect(Listeners listeners)
{
    m_listeners = std::move(listeners);
}

void PlaybackViewModel::Disconnect()
{
    const auto nobody = [] {};
    Connect({nobody, nobody, nobody, nobody});
}

void PlaybackViewModel::Open(const std::vector<std::wstring>& paths, Placing placing)
{
    m_notices.Hide();
    m_library.Find({paths.begin(), paths.end()},
                   [this, placing](const FoundSongs& found) { Take(found, placing); });
}

void PlaybackViewModel::OpenFromOutside(const std::vector<std::wstring>& paths)
{
    const auto now = std::chrono::steady_clock::now();
    const bool belongsToLast = now - std::exchange(m_lastFromOutside, now) < OneSelection;
    Open(paths, belongsToLast ? Placing::AtTheEnd : Placing::Replace);
}

void PlaybackViewModel::Take(const FoundSongs& found, Placing placing)
{
    const Texts& texts = CurrentTexts();
    for (const slipway::FileError& error : found.errors)
    {
        m_errors.Log(L"Songs", std::format(L"{} (error {})", error.path, error.code));
    }
    if (!found.errors.empty())
    {
        m_notices.Show(std::format(L"{}: {}", found.errors.back().path, found.errors.back().Message()));
    }
    else if (found.leftOut > 0)
    {
        m_notices.Show(texts.leftOut(found.leftOut));
    }
    else if (found.songs.empty())
    {
        m_notices.Show(texts.noSongs());
    }
    if (found.songs.empty())
    {
        return;
    }
    const bool isFirst = placing == Placing::Replace || m_queue.Songs().empty();
    if (isFirst)
    {
        m_queue.Replace(found.songs);
        if (m_settings.Current().isShuffled)
        {
            m_queue.Shuffle(std::random_device{}());
        }
        Play(*m_queue.First());
        return;
    }
    m_queue.Add(found.songs);
    PlanNext();
    QueueChanged();
}

const PlayQueue& PlaybackViewModel::Queue() const noexcept
{
    return m_queue;
}

void PlaybackViewModel::Play(int64_t id)
{
    const QueuedSong* const song = m_queue.Find(id);
    if (!song)
    {
        return;
    }
    m_queue.Select(id);
    m_opening = id;
    m_player.Open({song->file, id});
    PlanNext();
    QueueChanged();
}

bool PlaybackViewModel::CanPlayNext() const noexcept
{
    return m_queue.Next().has_value();
}

void PlaybackViewModel::PlayNext()
{
    if (const std::optional<int64_t> next = m_queue.Next())
    {
        Play(*next);
    }
}

void PlaybackViewModel::PlayPrevious()
{
    const std::optional<int64_t> previous = m_queue.Previous();
    if (!previous || (!m_opening && Position() > SecondsToGoBack))
    {
        JumpTo(0);
        return;
    }
    Play(*previous);
}

void PlaybackViewModel::Remove(int64_t id)
{
    // The present song plays to its end.
    m_queue.Remove(id);
    PlanNext();
    QueueChanged();
}

void PlaybackViewModel::Arrange(const std::vector<int64_t>& ids)
{
    m_queue.Arrange(ids);
    PlanNext();
    QueueChanged();
}

void PlaybackViewModel::SetShuffled(bool isShuffled)
{
    if (isShuffled)
    {
        m_queue.Shuffle(std::random_device{}());
    }
    else
    {
        m_queue.StopShuffling();
    }
    m_settings.Change([isShuffled](Settings& settings) { settings.isShuffled = isShuffled; });
    PlanNext();
    QueueChanged();
}

void PlaybackViewModel::ChangeRepeat()
{
    const Repeat before = m_queue.RepeatMode();
    const Repeat repeat = before == Repeat::Off   ? Repeat::All
                          : before == Repeat::All ? Repeat::One
                                                  : Repeat::Off;
    m_queue.SetRepeat(repeat);
    m_settings.Change([repeat](Settings& settings) { settings.repeat = repeat; });
    PlanNext();
    QueueChanged();
}

void PlaybackViewModel::SaveQueue(const std::wstring& playlist)
{
    std::vector<std::filesystem::path> songs;
    for (const QueuedSong& song : m_queue.Songs())
    {
        songs.push_back(song.file);
    }
    m_library.Save(std::move(songs), playlist, [this](const slipway::FileError& error) {
        m_errors.Log(L"Playlist", std::format(L"{} (error {})", error.path, error.code));
        m_notices.Show(error.Message());
    });
}

void PlaybackViewModel::PlanNext()
{
    const std::optional<int64_t> next = m_queue.Following();
    const QueuedSong* const song = next ? m_queue.Find(*next) : nullptr;
    m_player.SetNext(song ? std::optional<SongFile>{{song->file, song->id}} : std::nullopt);
}

void PlaybackViewModel::QueueChanged()
{
    m_listeners.queueChanged();
}

void PlaybackViewModel::Skip(const slipway::FileError& error, int64_t id)
{
    m_errors.Log(L"Song", std::format(L"{} (error {})", error.path, error.code));
    m_queue.MarkUnreadable(id);
    ++m_unreadable;
    const std::wstring name = std::filesystem::path{error.path}.filename().wstring();
    const std::wstring reason = std::format(L"{}: {}", name, error.Message());
    m_notices.Show(m_unreadable == 1
                       ? reason
                       : std::format(L"{} {}", CurrentTexts().unreadableSongs(m_unreadable), reason));
    if (m_queue.Present() != id)
    {
        // It was only the next one, and there is time for another.
        PlanNext();
    }
    else if (const std::optional<int64_t> next = m_queue.Next())
    {
        Play(*next);
        return;
    }
    else if (std::exchange(m_opening, std::nullopt) && m_song && m_queue.Find(m_song->file.entry))
    {
        // The song before is still there.
        m_queue.Select(m_song->file.entry);
        PlanNext();
    }
    QueueChanged();
}

const OpenedSong* PlaybackViewModel::Song() const noexcept
{
    return m_song.get();
}

std::wstring PlaybackViewModel::Name() const
{
    return m_song ? m_song->file.path.stem().wstring() : std::wstring{};
}

std::wstring PlaybackViewModel::Title() const
{
    if (!m_info || m_info->title.empty())
    {
        return Name();
    }
    return m_info->artist.empty() ? m_info->title : std::format(L"{} - {}", m_info->artist, m_info->title);
}

const std::shared_ptr<const TrackInfo>& PlaybackViewModel::Info() const noexcept
{
    return m_info;
}

void PlaybackViewModel::SongMayHaveChanged()
{
    const std::shared_ptr<const OpenedSong> song = m_player.Song();
    if (song && song != m_song)
    {
        m_song = song;
        m_info = nullptr;
        m_jump.reset();
        m_recentFiles.Add(song->file.path.wstring());
        if (!m_opening || m_opening == song->file.entry)
        {
            m_opening.reset();
            m_unreadable = 0;
            if (m_queue.Find(song->file.entry))
            {
                m_queue.Select(song->file.entry);
            }
            PlanNext();
            QueueChanged();
        }
        m_library.ReadInfo(song->file.path, [this,
                                             number = song->number](std::shared_ptr<const TrackInfo> info) {
            if (m_song->number != number)
            {
                return;
            }
            if (info->error)
            {
                m_errors.Log(L"Song", std::format(L"{} (error {})", info->error->path, info->error->code));
            }
            m_info = std::move(info);
            m_listeners.infoChanged();
        });
        m_listeners.songChanged();
    }
    else if (song && !m_opening && m_player.HasEnded() && m_queue.Following())
    {
        // Something was added in the last moment.
        Play(*m_queue.Following());
    }
    m_listeners.stateChanged();
}

bool PlaybackViewModel::IsPlaying() const noexcept
{
    return m_player.IsPlaying();
}

void PlaybackViewModel::TogglePlaying()
{
    m_player.Play(!m_player.IsPlaying());
    m_listeners.stateChanged();
}

double PlaybackViewModel::Position()
{
    const SongMoment moment = m_player.At(slipway::CurrentCounter());
    if (!m_song || moment.song != m_song->number)
    {
        return 0;
    }
    if (m_jump && (std::abs(moment.seconds - m_jump->seconds) < JumpAccuracy ||
                   std::chrono::steady_clock::now() > m_jump->until))
    {
        m_jump.reset();
    }
    return std::min(m_jump ? m_jump->seconds : moment.seconds, m_song->seconds);
}

void PlaybackViewModel::JumpTo(double seconds)
{
    if (m_song)
    {
        const double place = std::clamp(seconds, 0.0, m_song->seconds);
        m_jump = {place, std::chrono::steady_clock::now() + LongestJump};
        m_player.JumpTo(place);
        m_listeners.stateChanged();
    }
}

void PlaybackViewModel::JumpBy(double seconds)
{
    JumpTo(Position() + seconds);
}

double PlaybackViewModel::Volume() const noexcept
{
    return m_settings.Current().volume;
}

void PlaybackViewModel::SetVolume(double volume)
{
    const double wanted = std::clamp(volume, 0.0, 1.0);
    m_player.SetVolume(static_cast<float>(wanted));
    m_settings.Change([wanted](Settings& settings) { settings.volume = wanted; });
    m_listeners.stateChanged();
}

const Player& PlaybackViewModel::Source() const noexcept
{
    return m_player;
}

void PlaybackViewModel::OutputChanged(const slipway::OutputChange& change)
{
    using enum slipway::OutputState;
    if (change.state == Starting)
    {
        return;
    }
    m_logger.Write(slipway::LogLevel::Info, L"Sound",
                   change.state == Ready ? change.description : L"No device can be used");
    if (!m_player.IsPlaying() || (change.state == Ready && !change.isOtherDevice))
    {
        return;
    }
    // Nobody wants to hear the music from the loudspeaker because the headphones were unplugged.
    m_player.Play(false);
    const Texts& texts = CurrentTexts();
    m_notices.Show(change.state == Ready   ? texts.deviceChanged()
                   : change.state == InUse ? texts.deviceInUse()
                                           : texts.noDevice());
    m_listeners.stateChanged();
}

} // namespace mirrie
