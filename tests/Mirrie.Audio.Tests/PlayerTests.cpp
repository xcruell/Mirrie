#include <CppUnitTest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <span>

#include "Player.h"
#include "TestSound.h"
#include "WaveFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

// Takes the place of the loudspeaker: renders when the test wants, and nothing can be heard.
class SilentPlayer
{
public:
    SilentPlayer()
        : m_player{{.changed = [this] { ++changes; },
                    .unreadable =
                        [this](const slipway::FileError&, const SongFile& file) {
                            lastUnreadable = file.entry;
                            ++errors;
                        },
                    .analyzed =
                        [this](const std::wstring&) {
                            ++analyses;
                            analysisGate.wait(true);
                        },
                    .outputChanged = [](const slipway::OutputChange&) {},
                    .failed = [this] { ++failures; }},
                   [this](slipway::AudioRenderer& renderer, wil::shared_event) {
                       m_renderer = &renderer;
                       return [this](int64_t) { return m_rendered.load(); };
                   }}
    {
        m_renderer->StartOutput(SoundRate);
    }

    Player& operator*() noexcept
    {
        return m_player;
    }
    Player* operator->() noexcept
    {
        return &m_player;
    }

    std::vector<float> Render(size_t frames)
    {
        std::vector<float> samples(frames * 2);
        for (size_t start = 0; start < frames; start += 480)
        {
            m_renderer->Render(
                std::span{samples}.subspan(start * 2, std::min<size_t>(480, frames - start) * 2));
            m_rendered += static_cast<int64_t>(std::min<size_t>(480, frames - start));
            // As fast as a device: the decoder has to keep up with that, but with no more.
            m_due = std::max(m_due, std::chrono::steady_clock::now()) + std::chrono::milliseconds{10};
            std::this_thread::sleep_until(m_due);
        }
        return samples;
    }

    // Until something is true that another thread does.
    template <typename Condition> void WaitFor(Condition condition)
    {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!condition())
        {
            Assert::IsTrue(std::chrono::steady_clock::now() < end, L"Nothing happened");
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
        }
    }

    void ChangeRate(int rate)
    {
        m_renderer->StartOutput(rate);
    }
    [[nodiscard]] bool IsIdle() const
    {
        return m_renderer->IsIdle();
    }

    std::atomic<int> changes{};
    std::atomic<int> errors{};
    std::atomic<int64_t> lastUnreadable{};
    std::atomic<int> analyses{};
    // Holds every analysis at its end while it is true.
    std::atomic<bool> analysisGate{};
    std::atomic<int> failures{};

private:
    slipway::AudioRenderer* m_renderer{};
    std::atomic<int64_t> m_rendered{};
    std::chrono::steady_clock::time_point m_due{};
    Player m_player;
};

// Rises evenly, so that every sample tells its place.
std::vector<float> Ramp(double seconds)
{
    std::vector<float> samples(static_cast<size_t>(seconds * SoundRate) * 2);
    for (size_t index = 0; index < samples.size(); ++index)
    {
        samples[index] = static_cast<float>(index / 2) / static_cast<float>(samples.size() / 2) * 0.8f;
    }
    return samples;
}

} // namespace

TEST_CLASS(PlayerTests)
{
public:
    TEST_METHOD(SongPlaysToItsEnd)
    {
        const auto file = m_folder.Save(L"ramp.wav", WaveFile(Ramp(2), SoundRate));
        SilentPlayer player;
        player->Open({file});
        player.WaitFor([&] { return player->Song() != nullptr && player->IsPlaying(); });
        Assert::AreEqual(2.0, player->Song()->seconds, 0.001);
        const std::vector<float> heard = player.Render(SoundRate);
        // Nothing is missing and nothing repeats after the first samples have faded in.
        const float step = 0.8f / (2 * SoundRate);
        for (size_t frame = SoundRate / 2; frame + 1 < heard.size() / 2; ++frame)
        {
            Assert::AreEqual(step, heard[frame * 2 + 2] - heard[frame * 2], 0.0001f);
        }
        const int before = player.changes;
        (void)player.Render(2 * SoundRate);
        player.WaitFor([&] { return player.changes > before; });
        Assert::IsFalse(player->IsPlaying());
        Assert::IsTrue(player.IsIdle());
        Assert::AreEqual(2.0, player->At(0).seconds, 0.001);

        // Once more from the start.
        player->Play(true);
        player.WaitFor([&] {
            (void)player.Render(480);
            return player->At(0).isMoving;
        });
        Assert::IsTrue(player->At(0).seconds < 0.5);
        Assert::AreEqual(0, player.failures.load());
    }

    TEST_METHOD(JumpsAndPausesDoNotClick)
    {
        TestSound sound{10};
        sound.AddSine(0, 10, 200, 0.5);
        SilentPlayer player;
        player->Open({m_folder.Save(L"sine.wav", WaveFile(sound.Samples(), SoundRate))});
        player.WaitFor([&] { return player->IsPlaying(); });
        std::vector<float> heard = player.Render(SoundRate / 2);
        const auto hear = [&](size_t frames) {
            const std::vector<float> more = player.Render(frames);
            heard.insert(heard.end(), more.begin(), more.end());
        };
        player->JumpTo(7.3);
        hear(SoundRate / 2);
        Assert::IsTrue(player->At(0).seconds > 7.3 && player->At(0).seconds < 7.9);
        player->Play(false);
        hear(SoundRate / 4);
        Assert::AreEqual(0.0f, heard.back());
        const double paused = player->At(0).seconds;
        hear(SoundRate / 4);
        Assert::AreEqual(paused, player->At(0).seconds);
        // Also while nothing plays.
        player->JumpTo(2);
        player.WaitFor([&] {
            hear(480);
            return player->At(0).seconds == 2;
        });
        player->Play(true);
        hear(SoundRate / 4);
        player->SetVolume(0.2f);
        hear(SoundRate / 4);
        float steepest = 0;
        for (size_t index = 2; index < heard.size(); ++index)
        {
            steepest = std::max(steepest, std::abs(heard[index] - heard[index - 2]));
        }
        // The sine itself changes by 0.013 from one sample to the next.
        Assert::IsTrue(steepest < 0.02f, std::to_wstring(steepest).c_str());
    }

    TEST_METHOD(AnotherDeviceContinuesAtTheSamePlace)
    {
        SilentPlayer player;
        player->Open({m_folder.Save(L"ramp.wav", WaveFile(Ramp(10), SoundRate))});
        player.WaitFor([&] { return player->IsPlaying(); });
        (void)player.Render(3 * SoundRate);
        const double before = player->At(0).seconds;
        player.ChangeRate(44100);
        player.WaitFor([&] {
            (void)player.Render(441);
            return player->At(0).isMoving;
        });
        const std::vector<float> heard = player.Render(4410);
        Assert::AreEqual(before + 0.1, player->At(0).seconds, 0.35);
        Assert::AreEqual(static_cast<float>(player->At(0).seconds / 10 * 0.8), heard.back(), 0.01f);
    }

    TEST_METHOD(UnreadableFilesLeaveTheSongPlaying)
    {
        SilentPlayer player;
        player->Open({m_folder.Save(L"ramp.wav", WaveFile(Ramp(5), SoundRate))});
        player.WaitFor([&] { return player->IsPlaying(); });
        player->Open({m_folder.Save(L"broken.mp3", "This is no music.")});
        player.WaitFor([&] { return player.errors == 1; });
        Assert::AreEqual(int64_t{1}, player->Song()->number);
        Assert::IsTrue(player->IsPlaying());
        player->Open({m_folder.Save(L"next.wav", WaveFile(Ramp(1), SoundRate))});
        player.WaitFor([&] { return player->Song()->number == 2; });
        (void)player.Render(SoundRate / 2);
        Assert::AreEqual(int64_t{2}, player->At(0).song);
    }

    TEST_METHOD(FeaturesAreReadyBeforeTheSound)
    {
        SilentPlayer player;
        player->Open(
            {m_folder.Save(L"drop.wav", WaveFile(TestSound::SongWithDrop(20, 10).Samples(), SoundRate))});
        player.WaitFor([&] { return player->IsPlaying(); });
        (void)player.Render(SoundRate);
        const auto song = player->Song();
        // Known before it is heard, even without the analysis.
        Assert::IsTrue(song->features.Live(player->At(0).seconds + 0.2).has_value());
        player.WaitFor([&] { return player.analyses == 1; });
        Assert::AreEqual(size_t{1}, song->features.Analysis()->Drops().size());
        Assert::AreEqual(0, player.failures.load());
    }

    // Its thread has a low priority, so on a busy computer nobody knows when it ends.
    TEST_METHOD(SlowAnalysisDoesNotDelayTheNextSong)
    {
        SilentPlayer player;
        player.analysisGate = true;
        const auto open = wil::scope_exit([&player] {
            player.analysisGate = false;
            player.analysisGate.notify_all();
        });
        player->Open({m_folder.Save(L"slow1.wav", WaveFile(Ramp(3), SoundRate)), 1});
        player.WaitFor([&] { return player.analyses == 1; });
        player->SetNext(SongFile{m_folder.Save(L"slow2.wav", WaveFile(Ramp(3), SoundRate)), 2});
        (void)player.Render(5 * SoundRate / 2);
        player.WaitFor([&] { return player->SongWith(2) != nullptr; });
        // Enough time to decode far more than what is played now.
        std::this_thread::sleep_for(std::chrono::milliseconds{500});
        (void)player.Render(SoundRate);
        Assert::AreEqual(int64_t{2}, player->At(0).song);
        Assert::AreEqual(0.5, player->At(0).seconds, 0.001);
    }

    // One long sound in three files has to sound like one.
    TEST_METHOD(SongsFollowWithoutAGap)
    {
        const std::vector<float> whole = Ramp(3);
        const auto part = [&](size_t index) {
            const std::span<const float> samples =
                std::span{whole}.subspan(index * SoundRate * 2, SoundRate * 2);
            return m_folder.Save(std::format(L"part{}.wav", index).c_str(),
                                 WaveFile({samples.begin(), samples.end()}, SoundRate));
        };
        SilentPlayer player;
        player->Open({part(0), 1});
        player->SetNext(SongFile{part(1), 2});
        player.WaitFor([&] { return player->IsPlaying() && player->SongWith(2) != nullptr; });
        Assert::AreEqual(int64_t{1}, player->Song()->number);
        std::vector<float> heard = player.Render(SoundRate + SoundRate / 2);
        Assert::AreEqual(int64_t{2}, player->At(0).song);
        Assert::AreEqual(0.5, player->At(0).seconds, 0.001);
        player.WaitFor([&] { return player->Song()->file.entry == 2; });
        player->SetNext(SongFile{part(2), 3});
        player.WaitFor([&] { return player->SongWith(3) != nullptr; });
        const std::vector<float> rest = player.Render(SoundRate + SoundRate / 4);
        heard.insert(heard.end(), rest.begin(), rest.end());
        const float step = 0.8f / (3 * SoundRate);
        for (size_t frame = SoundRate / 10; frame + 1 < heard.size() / 2; ++frame)
        {
            Assert::AreEqual(step, heard[frame * 2 + 2] - heard[frame * 2], 0.0001f,
                             std::to_wstring(frame).c_str());
        }
        (void)player.Render(SoundRate);
        player.WaitFor([&] { return player->HasEnded(); });
        Assert::IsFalse(player->IsPlaying());
        Assert::AreEqual(int64_t{3}, player->Song()->file.entry);
        Assert::AreEqual(0, player.failures.load());
    }

    TEST_METHOD(AnotherNextSongTakesThePlace)
    {
        const auto save = [&](const wchar_t* name, float level) {
            return m_folder.Save(name, WaveFile(std::vector<float>(SoundRate * 2, level), SoundRate));
        };
        SilentPlayer player;
        player->Open({save(L"first.wav", 0.1f), 1});
        player->SetNext(SongFile{save(L"wrong.wav", 0.5f), 2});
        player.WaitFor([&] { return player->SongWith(2) != nullptr; });
        (void)player.Render(SoundRate / 4);
        // Already waits in the buffer, and must not be heard.
        player->SetNext(SongFile{save(L"right.wav", 0.3f), 3});
        std::vector<float> heard;
        player.WaitFor([&] {
            const std::vector<float> more = player.Render(480);
            heard.insert(heard.end(), more.begin(), more.end());
            return player->At(0).song == 3;
        });
        Assert::IsTrue(std::ranges::max(heard) < 0.31f);
        // Jumping back does not lose the next song.
        player->SetNext(SongFile{save(L"last.wav", 0.2f), 4});
        player.WaitFor([&] {
            // The rest of the present song has to fit into the buffer first.
            (void)player.Render(480);
            return player->SongWith(4) != nullptr;
        });
        player->JumpTo(0.5);
        player.WaitFor([&] {
            (void)player.Render(480);
            return player->Song()->file.entry == 4;
        });
        Assert::AreEqual(0, player.failures.load());
    }

    TEST_METHOD(UnreadableNextSongIsReportedInTime)
    {
        SilentPlayer player;
        player->Open({m_folder.Save(L"first.wav", WaveFile(Ramp(2), SoundRate)), 1});
        player->SetNext(SongFile{m_folder.Save(L"broken.mp3", "This is no music."), 2});
        player.WaitFor([&] {
            (void)player.Render(480);
            return player.errors == 1;
        });
        Assert::AreEqual(int64_t{2}, player.lastUnreadable.load());
        // There is still time for the one after it.
        Assert::IsTrue(player->IsPlaying());
        player->SetNext(SongFile{m_folder.Save(L"third.wav", WaveFile(Ramp(1), SoundRate)), 3});
        player.WaitFor([&] {
            (void)player.Render(480);
            return player->Song()->file.entry == 3;
        });
        Assert::IsTrue(player->IsPlaying());
    }

private:
    TestFolder m_folder{L"Player"};
};

} // namespace mirrie::tests
