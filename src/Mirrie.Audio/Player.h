#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <wil/resource.h>

#include "Analysis/LiveFeatures.h"
#include "Analysis/SongFeatures.h"
#include "AudioDecoder.h"
#include "Playback/SongClock.h"
#include "Playback/SoundBuffer.h"
#include "Slipway.Core/Audio/AudioOutput.h"
#include "Slipway.Core/Audio/Limiter.h"
#include "Slipway.Core/Threads/CommandQueue.h"

namespace mirrie
{

// What to open. entry is a number of the caller, for example the one in a queue, and only comes back.
struct SongFile
{
    std::filesystem::path path;
    int64_t entry{};

    bool operator==(const SongFile&) const = default;
};

// An opened song. Never changes, apart from what is found out about its music.
struct OpenedSong
{
    // Counts the opened songs from 1.
    int64_t number;
    SongFile file;
    double seconds;
    SongFeatures features;
};

// Plays a file after the other without a gap, and measures them on the way. Three threads work here: one
// decodes, a little ahead of what is audible, one analyzes the whole song meanwhile, and the one of
// AudioOutput plays. Everything public may be called by any thread.
class Player : private slipway::AudioRenderer
{
public:
    // All of them are called by the threads of the player.
    struct Events
    {
        // Another song can be heard, or the last one has ended.
        std::function<void()> changed;
        // What was playing before goes on. If the next song cannot be read, there is none any more.
        std::function<void(slipway::FileError, SongFile)> unreadable;
        // For the log.
        std::function<void(std::wstring)> analyzed;
        std::function<void(const slipway::OutputChange&)> outputChanged;
        // Belongs into a catch block.
        std::function<void()> failed;
    };

    // Tells which frame of the output is audible at a time of the performance counter. Keeps the output
    // alive.
    using AudibleFrame = std::function<int64_t(int64_t counter)>;
    // Tests take the place of the device.
    using ConnectOutput =
        std::function<AudibleFrame(slipway::AudioRenderer& renderer, wil::shared_event wake)>;

    explicit Player(Events events);
    Player(Events events, const ConnectOutput& connect);
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // Plays from the start as soon as the first samples are there.
    void Open(SongFile file);
    // What follows the present song without a gap. Open forgets it, and it has to be set again as soon as the
    // next song can be heard.
    void SetNext(std::optional<SongFile> file);
    // Null before the first song.
    [[nodiscard]] std::shared_ptr<const OpenedSong> Song() const noexcept;
    // The present song, or the next one as soon as it is known. Null for all others.
    [[nodiscard]] std::shared_ptr<const OpenedSong> SongWith(int64_t number) const noexcept;

    // At the end, playing starts again.
    void Play(bool isPlaying);
    [[nodiscard]] bool IsPlaying() const noexcept;
    // Whether everything was played up to the end.
    [[nodiscard]] bool HasEnded() const noexcept;
    void JumpTo(double seconds);
    // From 0 to 1, as the ear judges it.
    void SetVolume(float volume) noexcept;

    // What is audible at this time of the performance counter, also slightly in the future.
    [[nodiscard]] SongMoment At(int64_t counter) const noexcept;

private:
    // From this place on, the buffer contains something else.
    struct Cue
    {
        uint64_t place;
        int64_t songFrame;
        int64_t frameRate;
        int64_t song;
        // Whether what lies before it is left out. Otherwise the sound simply goes on.
        bool isJump;
    };

    struct Wish
    {
        std::optional<SongFile> file;
        // Something else follows, or nothing at all.
        std::optional<std::optional<SongFile>> next;
        std::optional<double> seconds;
    };

    // The audio thread.
    void StartOutput(int frameRate) noexcept override;
    void Render(std::span<float> samples) noexcept override;
    [[nodiscard]] bool IsIdle() const noexcept override;
    [[nodiscard]] size_t RenderPart(std::span<float> samples, bool shouldSound) noexcept;
    // False if the cue is only on its way.
    [[nodiscard]] bool TakeJumps() noexcept;
    void PassInto() noexcept;
    void TellClock(bool isMoving) noexcept;

    // The decoding thread.
    void Decode();
    void Fulfill(const Wish& wish);
    // After the next song has become the present one.
    void NoticeSong();
    void OpenNow(const SongFile& file);
    void Plan(const std::optional<SongFile>& next);
    void AppendNext();
    [[nodiscard]] std::shared_ptr<OpenedSong> CreateSong(const SongFile& file);
    void ContinueAt(double seconds);
    void Tell(const Cue& cue);
    // False if there is no space or nothing left.
    [[nodiscard]] bool DecodeMore();
    [[nodiscard]] double HeardSeconds() const noexcept;

    void StartAnalysis(const std::shared_ptr<OpenedSong>& song);
    // The analyzing thread.
    void Analyze(const std::shared_ptr<OpenedSong>& song, std::stop_token stop) const;

    Events m_events;
    SoundBuffer m_buffer;
    SongClock m_clock;
    slipway::CommandQueue<Cue, 16> m_cues;
    std::atomic<std::shared_ptr<OpenedSong>> m_song;
    // Already in the buffer, but not audible yet.
    std::atomic<std::shared_ptr<OpenedSong>> m_following;
    std::atomic<int64_t> m_heardSong{};
    std::atomic<bool> m_shouldPlay{};
    std::atomic<bool> m_hasEnded{};
    std::atomic<float> m_volume{1};
    std::atomic<int> m_outputRate{};
    // Where the song ends in the buffer, as soon as that is known.
    static constexpr uint64_t Unknown = std::numeric_limits<uint64_t>::max();
    std::atomic<uint64_t> m_endPlace{Unknown};
    // On the way to the audio thread.
    std::atomic<int> m_jumps{};

    std::mutex m_wishLock;
    Wish m_wish;
    std::atomic<bool> m_isEnding{};
    wil::unique_event m_work{wil::EventOptions::None};
    wil::shared_event m_wake{wil::unique_event{wil::EventOptions::None}};

    // Only the audio thread.
    Cue m_cue{};
    std::optional<Cue> m_upcoming;
    slipway::Limiter m_limiter;
    int64_t m_renderedFrames{};
    float m_gain{};
    float m_heardVolume{1};
    bool m_isMoving{};
    bool m_needsClock{};

    // Only the decoding thread.
    std::optional<AudioDecoder> m_decoder;
    std::shared_ptr<OpenedSong> m_decodedSong;
    std::optional<SongFile> m_next;
    int64_t m_songCount{};
    std::optional<FeatureExtractor> m_extractor;
    LiveFeatures m_live;
    int64_t m_nextFeature{};
    int m_decoderRate{};
    bool m_isDecoded{true};
    bool m_hasReportedEnd{true};
    std::vector<float> m_piece;

    AudibleFrame m_audibleFrame;
    std::thread m_thread;
    std::jthread m_analysis;
};

} // namespace mirrie
