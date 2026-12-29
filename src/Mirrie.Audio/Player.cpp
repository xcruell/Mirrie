#include "Player.h"

#include <algorithm>
#include <cmath>
#include <format>

#include <wil/com.h>
#include <wil/result.h>

#include "Slipway.Core/Platform/PerformanceCounter.h"
#include "SongMeasurement.h"

namespace mirrie
{

namespace
{

// Enough for the fastest devices.
constexpr size_t BufferFrames = 1 << 19;
// So far the decoder is ahead of the sound. Long enough for a slow disk.
constexpr double SecondsAhead = 1.5;
constexpr size_t FramesAtOnce = 2048;
// Short enough to seem immediate, and long enough to not click.
constexpr float FadeSeconds = 0.008f;

} // namespace

Player::Player(Events events)
    : Player{std::move(events), [this](slipway::AudioRenderer& renderer, wil::shared_event wake) {
                 const auto output = std::make_shared<slipway::AudioOutput>(
                     renderer, std::move(wake),
                     [this](const slipway::OutputChange& change) { m_events.outputChanged(change); },
                     [this] { m_events.failed(); });
                 return [output](int64_t counter) { return output->AudibleFrame(counter); };
             }}
{
}

Player::Player(Events events, const ConnectOutput& connect)
    : m_events{std::move(events)}, m_buffer{BufferFrames}, m_piece(FramesAtOnce * 2)
{
    m_thread = std::thread{[this] { Decode(); }};
    m_audibleFrame = connect(*this, m_wake);
}

Player::~Player()
{
    m_audibleFrame = nullptr;
    m_isEnding = true;
    m_work.SetEvent();
    m_thread.join();
}

void Player::Open(SongFile file)
{
    {
        const std::scoped_lock lock{m_wishLock};
        m_wish = {.file = std::move(file)};
    }
    m_work.SetEvent();
}

void Player::SetNext(std::optional<SongFile> file)
{
    {
        const std::scoped_lock lock{m_wishLock};
        m_wish.next = std::move(file);
    }
    m_work.SetEvent();
}

std::shared_ptr<const OpenedSong> Player::Song() const noexcept
{
    return m_song.load();
}

std::shared_ptr<const OpenedSong> Player::SongWith(int64_t number) const noexcept
{
    // In this order, because the next song becomes the present one before its other place is cleared.
    for (const auto* place : {&m_following, &m_song})
    {
        if (const auto song = place->load(); song && song->number == number)
        {
            return song;
        }
    }
    return nullptr;
}

void Player::Play(bool isPlaying)
{
    if (isPlaying && m_hasEnded)
    {
        JumpTo(0);
    }
    m_shouldPlay = isPlaying;
    m_wake.SetEvent();
}

bool Player::IsPlaying() const noexcept
{
    return m_shouldPlay;
}

bool Player::HasEnded() const noexcept
{
    return m_hasEnded;
}

void Player::JumpTo(double seconds)
{
    {
        const std::scoped_lock lock{m_wishLock};
        m_wish.seconds = seconds;
    }
    m_work.SetEvent();
}

void Player::SetVolume(float volume) noexcept
{
    m_volume = volume * volume;
}

SongMoment Player::At(int64_t counter) const noexcept
{
    return m_clock.At(m_audibleFrame(counter));
}

void Player::StartOutput(int frameRate) noexcept
{
    m_outputRate = frameRate;
    m_limiter.Reset();
    // Whatever was decoded for another rate would sound too high or too low.
    m_work.SetEvent();
}

bool Player::IsIdle() const noexcept
{
    return m_gain == 0 && !m_shouldPlay && m_jumps == 0;
}

bool Player::TakeJumps() noexcept
{
    while (m_jumps > 0)
    {
        const std::optional<Cue> next = m_upcoming ? std::exchange(m_upcoming, std::nullopt) : m_cues.Pop();
        if (!next)
        {
            return false;
        }
        if (next->isJump)
        {
            m_cue = *next;
            --m_jumps;
        }
    }
    m_buffer.SkipTo(m_cue.place);
    m_heardSong = m_cue.song;
    m_isMoving = false;
    m_needsClock = true;
    return true;
}

void Player::PassInto() noexcept
{
    if (!m_upcoming)
    {
        m_upcoming = m_cues.Pop();
    }
    if (m_upcoming && !m_upcoming->isJump && m_buffer.Start() == m_upcoming->place)
    {
        m_cue = *std::exchange(m_upcoming, std::nullopt);
        m_heardSong = m_cue.song;
        m_needsClock = true;
        m_work.SetEvent();
    }
}

void Player::TellClock(bool isMoving) noexcept
{
    if (isMoving == m_isMoving && !m_needsClock)
    {
        return;
    }
    m_isMoving = isMoving;
    m_needsClock = false;
    m_clock.Add({.outputFrame = m_renderedFrames,
                 .songFrame = m_cue.songFrame + static_cast<int64_t>(m_buffer.Start() - m_cue.place),
                 .frameRate = m_cue.frameRate,
                 .song = m_cue.song,
                 .moving = isMoving ? 1 : 0});
}

size_t Player::RenderPart(std::span<float> samples, bool shouldSound) noexcept
{
    const float step = 1 / (FadeSeconds * static_cast<float>(m_cue.frameRate));
    size_t frames = std::min(samples.size() / 2, m_buffer.Waiting());
    if (m_upcoming && !m_upcoming->isJump)
    {
        frames = std::min(frames, static_cast<size_t>(m_upcoming->place - m_buffer.Start()));
    }
    if (!shouldSound)
    {
        // No farther than to the end of the fade.
        frames = std::min(frames, static_cast<size_t>(std::ceil(m_gain / step)));
    }
    if (frames == 0)
    {
        return 0;
    }
    TellClock(true);
    m_buffer.Read(samples.first(frames * 2));
    const float volume = m_volume;
    for (size_t frame = 0; frame < frames; ++frame)
    {
        m_gain = std::clamp(m_gain + (shouldSound ? step : -step), 0.0f, 1.0f);
        m_heardVolume += std::clamp(volume - m_heardVolume, -step, step);
        samples[frame * 2] *= m_gain * m_heardVolume;
        samples[frame * 2 + 1] *= m_gain * m_heardVolume;
    }
    m_renderedFrames += static_cast<int64_t>(frames);
    return frames;
}

void Player::Render(std::span<float> samples) noexcept
{
    std::span<float> rest = samples;
    while (!rest.empty())
    {
        const bool isUsable = m_cue.frameRate == m_outputRate && m_cue.song > 0;
        const bool isJumping = m_jumps > 0;
        if (isUsable && !isJumping)
        {
            PassInto();
        }
        const bool shouldSound = isUsable && m_shouldPlay && !isJumping;
        const size_t frames = isUsable && (shouldSound || m_gain > 0) ? RenderPart(rest, shouldSound) : 0;
        rest = rest.subspan(frames * 2);
        if (frames > 0)
        {
            continue;
        }
        // Paused, at a jump, at the end, or the decoder is late.
        m_gain = 0;
        if (isJumping && TakeJumps())
        {
            continue;
        }
        if (isUsable && !isJumping && m_buffer.Start() == m_endPlace && !m_hasEnded)
        {
            m_shouldPlay = false;
            m_hasEnded = true;
            m_work.SetEvent();
        }
        TellClock(false);
        std::ranges::fill(rest, 0.0f);
        m_renderedFrames += static_cast<int64_t>(rest.size() / 2);
        break;
    }
    m_limiter.Process(samples);
    if (static_cast<double>(m_buffer.Waiting()) < SecondsAhead / 2 * m_outputRate)
    {
        m_work.SetEvent();
    }
}

void Player::Decode()
{
    try
    {
        const auto apartment = wil::CoInitializeEx(COINIT_MULTITHREADED);
        while (!m_isEnding)
        {
            Wish wish;
            {
                const std::scoped_lock lock{m_wishLock};
                wish = std::exchange(m_wish, {});
            }
            Fulfill(wish);
            if (!DecodeMore())
            {
                m_work.wait();
            }
        }
        // The decoder needs COM until its end.
        m_analysis = {};
        m_decoder.reset();
    }
    catch (...)
    {
        m_events.failed();
    }
}

void Player::NoticeSong()
{
    const auto following = m_following.load();
    if (following && m_heardSong == following->number)
    {
        m_song = following;
        m_following = nullptr;
        m_events.changed();
    }
}

void Player::Fulfill(const Wish& wish)
{
    NoticeSong();
    if (m_hasEnded && !m_hasReportedEnd)
    {
        m_hasReportedEnd = true;
        m_events.changed();
    }
    if (m_outputRate == 0)
    {
        // The output is only starting. It sets the event afterwards.
        const std::scoped_lock lock{m_wishLock};
        if (!m_wish.file)
        {
            // What was wished meanwhile counts more.
            m_wish = {.file = wish.file,
                      .next = m_wish.next ? m_wish.next : wish.next,
                      .seconds = m_wish.seconds ? m_wish.seconds : wish.seconds};
        }
        return;
    }
    if (wish.file)
    {
        OpenNow(*wish.file);
    }
    if (wish.next)
    {
        Plan(*wish.next);
    }
    if (wish.seconds && m_song.load())
    {
        ContinueAt(*wish.seconds);
    }
    else if (m_decoder && m_decoderRate != m_outputRate)
    {
        ContinueAt(HeardSeconds());
    }
}

std::shared_ptr<OpenedSong> Player::CreateSong(const SongFile& file)
{
    const int rate = m_outputRate;
    slipway::Result<AudioDecoder> opened = AudioDecoder::Open(file.path, rate);
    if (!opened.HasValue())
    {
        m_events.unreadable(opened.Error(), file);
        return nullptr;
    }
    m_decoder = std::move(opened).Value();
    m_decoderRate = rate;
    m_decodedSong =
        std::make_shared<OpenedSong>(++m_songCount, file, static_cast<double>(m_decoder->Length()) / rate);
    return m_decodedSong;
}

void Player::OpenNow(const SongFile& file)
{
    const std::shared_ptr<OpenedSong> song = CreateSong(file);
    if (!song)
    {
        return;
    }
    m_live = {};
    m_following = nullptr;
    m_next.reset();
    m_song = song;
    ContinueAt(0);
    m_shouldPlay = true;
    m_wake.SetEvent();
    StartAnalysis(song);
    m_events.changed();
}

void Player::Plan(const std::optional<SongFile>& next)
{
    if (const auto following = m_following.load())
    {
        if (next == following->file)
        {
            return;
        }
        // It already lies behind the end of the present song, and has to go again.
        ContinueAt(HeardSeconds());
    }
    m_next = next;
}

void Player::AppendNext()
{
    m_endPlace = Unknown;
    if (m_hasEnded)
    {
        // Too late. Whoever hears about the end decides what comes now.
        return;
    }
    const SongFile file = *std::exchange(m_next, std::nullopt);
    const std::shared_ptr<OpenedSong> song = CreateSong(file);
    if (!song)
    {
        m_endPlace = m_buffer.End();
        return;
    }
    m_nextFeature = 0;
    m_extractor.emplace(m_decoderRate);
    m_isDecoded = false;
    m_following = song;
    Tell({m_buffer.End(), 0, m_decoderRate, song->number, false});
    StartAnalysis(song);
}

void Player::Tell(const Cue& cue)
{
    // The queue only fills up while the output rests, and the latest jump is the only one that counts.
    while (!m_cues.Push(cue))
    {
        m_wake.SetEvent();
        SwitchToThread();
    }
}

void Player::StartAnalysis(const std::shared_ptr<OpenedSong>& song)
{
    // The one before may still be measured. Waiting for it here would delay the sound.
    m_analysis.request_stop();
    m_analysis = std::jthread{[this, song, before = std::move(m_analysis)](std::stop_token stop) mutable {
        try
        {
            before = {};
            const auto apartment = wil::CoInitializeEx(COINIT_MULTITHREADED);
            THROW_IF_WIN32_BOOL_FALSE(SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL));
            Analyze(song, stop);
        }
        catch (...)
        {
            m_events.failed();
        }
    }};
}

void Player::Analyze(const std::shared_ptr<OpenedSong>& song, std::stop_token stop) const
{
    const int64_t start = slipway::CurrentCounter();
    const slipway::Result<std::vector<SoundFrame>> frames = MeasureSong(song->file.path, stop);
    if (!frames.HasValue())
    {
        // The song can still be played up to the damaged part, and says so itself there.
        m_events.analyzed(std::format(L"The analysis failed with error {}", frames.Error().code));
        return;
    }
    if (stop.stop_requested())
    {
        return;
    }
    if (frames.Value().empty())
    {
        m_events.analyzed(L"The song is empty or too long for an analysis");
        return;
    }
    const auto analysis = std::make_shared<const SongAnalysis>(frames.Value());
    song->features.Adopt(analysis);
    const double seconds = static_cast<double>(slipway::CurrentCounter() - start) /
                           static_cast<double>(slipway::CounterFrequency());
    const MusicFeatures middle = analysis->At(song->seconds / 2);
    m_events.analyzed(
        std::format(L"Analyzed {:.0f} s of music in {:.2f} s: {:.1f} beats a minute, confidence "
                    L"{:.2f}, {} drops",
                    song->seconds, seconds, middle.tempo, middle.beatConfidence, analysis->Drops().size()));
}

double Player::HeardSeconds() const noexcept
{
    return At(slipway::CurrentCounter()).seconds;
}

void Player::ContinueAt(double seconds)
{
    const std::shared_ptr<OpenedSong> song = m_song.load();
    const int rate = m_outputRate;
    if (const auto dropped = m_following.exchange(nullptr); dropped && !m_next)
    {
        // Is appended again at the end.
        m_next = dropped->file;
    }
    if (!m_decoder || m_decoderRate != rate || m_decodedSong != song)
    {
        slipway::Result<AudioDecoder> opened = AudioDecoder::Open(song->file.path, rate);
        if (!opened.HasValue())
        {
            // The device has changed while the drive was removed, for example.
            m_decoder.reset();
            m_shouldPlay = false;
            m_events.unreadable(opened.Error(), song->file);
            m_events.changed();
            return;
        }
        m_decoder = std::move(opened).Value();
        m_decoderRate = rate;
        m_decodedSong = song;
    }
    const double place = std::clamp(seconds, 0.0, song->seconds);
    if (const auto error = m_decoder->JumpTo(std::llround(place * rate)))
    {
        m_shouldPlay = false;
        m_events.unreadable(*error, song->file);
        m_events.changed();
        return;
    }
    m_nextFeature = std::llround(place * FeaturesPerSecond);
    m_extractor.emplace(rate);
    m_isDecoded = false;
    m_hasReportedEnd = false;
    m_endPlace = Unknown;
    m_hasEnded = false;
    // The audio thread waits for it from now on.
    ++m_jumps;
    Tell({m_buffer.End(), std::llround(place * rate), rate, song->number, true});
    m_wake.SetEvent();
}

bool Player::DecodeMore()
{
    // What waits before a cue is left out soon, but takes up space until then.
    const uint64_t ahead = m_buffer.Waiting();
    if (!m_decoder || (m_isDecoded && (!m_next || m_hasEnded)) || m_decoderRate != m_outputRate ||
        static_cast<double>(ahead) > SecondsAhead * m_decoderRate || m_buffer.Free() < FramesAtOnce)
    {
        return false;
    }
    if (m_isDecoded)
    {
        AppendNext();
        return true;
    }
    const slipway::Result<size_t> read = m_decoder->Read(m_piece);
    if (!read.HasValue())
    {
        m_events.unreadable(read.Error(), m_decodedSong->file);
    }
    const std::span<const float> samples = std::span{m_piece}.first(read.HasValue() ? read.Value() : 0);
    m_extractor->Push(samples, [&](const SoundFrame& frame) {
        m_decodedSong->features.AddLive(m_nextFeature++, m_live.Next(frame));
    });
    m_buffer.Write(samples);
    if (samples.size() < m_piece.size())
    {
        m_isDecoded = true;
        m_endPlace = m_next ? Unknown : m_buffer.End();
    }
    return true;
}

} // namespace mirrie
