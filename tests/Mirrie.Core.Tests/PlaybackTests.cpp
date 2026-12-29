#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

#include "Analysis/MusicFollower.h"
#include "Playback/Afterglow.h"
#include "Playback/PictureClock.h"
#include "Playback/Resampler.h"
#include "Playback/SongClock.h"
#include "Playback/SoundBuffer.h"
#include "Playback/StepTimer.h"
#include "Styles/StageValues.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

TEST_CLASS(PlaybackTests)
{
public:
    TEST_METHOD(BufferKeepsTheOrder)
    {
        SoundBuffer buffer{10};
        float written = 0;
        float read = 0;
        for (int round = 0; round < 50; ++round)
        {
            std::vector<float> in(14);
            std::iota(in.begin(), in.end(), written);
            written += 14;
            buffer.Write(in);
            Assert::AreEqual(size_t{3}, buffer.Free());
            std::vector<float> out(14);
            buffer.Read(out);
            for (const float value : out)
            {
                Assert::AreEqual(read++, value);
            }
        }
        buffer.Write(std::vector<float>{1, 1, 2, 2, 3, 3});
        buffer.SkipTo(buffer.End() - 1);
        std::vector<float> last(2);
        buffer.Read(last);
        Assert::AreEqual(3.0f, last[0]);
        Assert::AreEqual(size_t{0}, buffer.Waiting());
    }

    TEST_METHOD(ClockKnowsWhatIsStillAudible)
    {
        SongClock clock;
        Assert::AreEqual(int64_t{0}, clock.At(100).song);
        clock.Add({.outputFrame = 1000, .songFrame = 0, .frameRate = 100, .song = 1, .moving = 1});
        Assert::AreEqual(2.0, clock.At(1200).seconds);
        // Rendered already, but the listener still hears the place before the jump.
        clock.Add({.outputFrame = 1300, .songFrame = 5000, .frameRate = 100, .song = 1, .moving = 1});
        Assert::AreEqual(2.9, clock.At(1290).seconds, 1e-9);
        Assert::AreEqual(50.1, clock.At(1310).seconds, 1e-9);
        clock.Add({.outputFrame = 1400, .songFrame = 5100, .frameRate = 100, .song = 1, .moving = 0});
        Assert::AreEqual(51.0, clock.At(9999).seconds);
        Assert::IsFalse(clock.At(9999).isMoving);
    }

    TEST_METHOD(AnalysisTakesOverGently)
    {
        SongFeatures song;
        MusicFeatures loud;
        loud.bass = 1;
        for (int64_t number = 0; number < 1000; ++number)
        {
            song.AddLive(number, loud);
        }
        MusicFollower follower;
        float before = 0;
        for (int step = 0; step < 5 * StepsPerSecond; ++step)
        {
            if (step == StepsPerSecond)
            {
                // It thinks that the song is silent.
                song.Adopt(std::make_shared<const SongAnalysis>(std::vector<SoundFrame>(1000)));
            }
            const float bass = follower.Next(song, static_cast<double>(step) / StepsPerSecond).bass;
            Assert::IsTrue(std::abs(bass - before) < 0.08f);
            before = bass;
        }
        Assert::AreEqual(0.0f, before, 0.001f);
    }

    TEST_METHOD(MusicFadesInAPause)
    {
        SongFeatures song;
        MusicFeatures loud;
        loud.loudness = 1;
        loud.lowOnset = 1;
        loud.brightness = 0.7f;
        song.AddLive(0, loud);
        MusicFollower follower;
        for (int step = 0; step < StepsPerSecond; ++step)
        {
            (void)follower.Next(song, 0);
        }
        Assert::IsTrue(follower.Rest().loudness > 0.9f);
        for (int step = 0; step < 4 * StepsPerSecond; ++step)
        {
            (void)follower.Rest();
        }
        // Something always moves, but nothing strikes any more.
        Assert::AreEqual(0.25f, follower.Rest().loudness);
        Assert::AreEqual(0.0f, follower.Rest().lowOnset);
        Assert::AreEqual(0.7f, follower.Rest().brightness, 0.001f);
        Assert::IsTrue(follower.Next(song, 0).loudness > 0);
    }

    // The picture never stands still while one can see it.
    TEST_METHOD(PictureGoesOnAndFadesAfterTheMusic)
    {
        Afterglow afterglow;
        Assert::IsTrue(afterglow.IsDark());
        const auto pass = [&](double seconds, bool isMoving) {
            constexpr double Picture = 1 / 144.0;
            float before = afterglow.Light();
            for (double time = 0; time < seconds; time += Picture)
            {
                afterglow.Pass(Picture, isMoving);
                Assert::IsTrue(std::abs(afterglow.Light() - before) < 0.02f, L"The light jumps.");
                before = afterglow.Light();
            }
        };
        pass(2, true);
        Assert::AreEqual(1.0f, afterglow.Light());
        pass(19, false);
        Assert::AreEqual(1.0f, afterglow.Light());
        pass(5, false);
        Assert::IsTrue(afterglow.Light() > 0.2f && afterglow.Light() < 0.8f && !afterglow.IsDark());
        // The next song comes in the middle of it.
        pass(1, true);
        Assert::AreEqual(1.0f, afterglow.Light());
        pass(30, false);
        Assert::IsTrue(afterglow.IsDark());
        afterglow.Renew();
        Assert::IsFalse(afterglow.IsDark());
        pass(1, false);
        Assert::AreEqual(1.0f, afterglow.Light());
    }

    TEST_METHOD(PicturesMoveEvenly)
    {
        // Wakes up a little early or late, on a screen with 120 pictures.
        PictureClock clock;
        double before = 0;
        for (int picture = 0; picture < 600; ++picture)
        {
            const double exact = 10 + picture / 120.0;
            const double shown = clock.Next(exact + ((picture * 7) % 5 - 2) * 0.001);
            if (picture > 200)
            {
                Assert::AreEqual(1 / 120.0, shown - before, 0.0006);
                Assert::AreEqual(exact + 2 / 120.0, shown, 0.002);
            }
            before = shown;
        }
        // After a break it starts again at once.
        Assert::AreEqual(100 + 2 / 120.0, clock.Next(100), 0.001);
    }

    TEST_METHOD(StepsFollowTheMusic)
    {
        StepTimer timer;
        int64_t next = 0;
        for (int picture = 0; picture < 288; ++picture)
        {
            const StepPlan plan = timer.Next({1, picture / 144.0, true}, 1 / 144.0);
            Assert::AreEqual(next, plan.first);
            Assert::IsTrue(plan.count <= 1 && plan.share >= 0 && plan.share <= 1);
            next += plan.count;
        }
        // The last step is always at or right after the moment to show.
        Assert::AreEqual(int64_t{121}, next);
        // A short delay is caught up, a jump is not.
        Assert::AreEqual(3, timer.Next({1, 2.049, true}, 0.05).count);
        const StepPlan jump = timer.Next({1, 50, true}, 0.01);
        Assert::AreEqual(int64_t{3000}, jump.first);
        Assert::AreEqual(1, jump.count);
        // Paused, the pictures go on.
        int count = 0;
        for (int picture = 0; picture < 60; ++picture)
        {
            count += timer.Next({1, 50, false}, 1 / 60.0).count;
        }
        Assert::IsTrue(std::abs(count - 60) <= 1);
        Assert::AreEqual(int64_t{0}, timer.Next({2, 0, true}, 0.01).first);
    }

    TEST_METHOD(ResamplingKeepsTheSound)
    {
        for (const auto& [from, to] :
             {std::pair{44100, 48000}, {44100, 192000}, {96000, 44100}, {8000, 48000}})
        {
            constexpr double Pitch = 1000;
            const auto wave = [](double seconds) {
                return static_cast<float>(0.5 * std::sin(seconds * Pitch * 2 * std::numbers::pi));
            };
            std::vector<float> source;
            for (int frame = 0; frame < from; ++frame)
            {
                source.push_back(wave(static_cast<double>(frame) / from));
                source.push_back(-source.back());
            }
            Resampler resampler{from, to};
            std::vector<float> all;
            std::vector<float> piece(1000);
            for (size_t place = 0; place < source.size(); place += 700)
            {
                resampler.Add(std::span{source}.subspan(place, std::min<size_t>(700, source.size() - place)));
                for (size_t count = piece.size(); count == piece.size();)
                {
                    count = resampler.Take(piece);
                    all.insert(all.end(), piece.begin(), piece.begin() + static_cast<ptrdiff_t>(count));
                }
            }
            resampler.Finish();
            const size_t before = all.size();
            all.resize(before + 2000);
            all.resize(before + resampler.Take(std::span{all}.subspan(before)));
            Assert::AreEqual(static_cast<size_t>(to) * 2, all.size());
            Assert::AreEqual(int64_t{to}, resampler.LengthOf(from));
            float largest = 0;
            for (int frame = to / 10; frame < to * 9 / 10; ++frame)
            {
                const float expected = wave(static_cast<double>(frame) / to);
                largest = std::max({largest, std::abs(expected - all[static_cast<size_t>(frame) * 2]),
                                    std::abs(expected + all[static_cast<size_t>(frame) * 2 + 1])});
            }
            Assert::IsTrue(largest < 0.0002f);
        }
    }

    // What the lower rate cannot carry must go. Otherwise it would come back as a wrong tone.
    TEST_METHOD(ResamplingLeavesOutWhatDoesNotFit)
    {
        constexpr int From = 96000;
        constexpr int To = 44100;
        std::vector<float> source;
        for (int frame = 0; frame < From; ++frame)
        {
            source.push_back(static_cast<float>(std::sin(frame * 30000.0 / From * 2 * std::numbers::pi)));
            source.push_back(0);
        }
        Resampler resampler{From, To};
        Assert::AreEqual(int64_t{0}, resampler.StartAt(0));
        resampler.Add(source);
        std::vector<float> result(To);
        Assert::AreEqual(result.size(), resampler.Take(result));
        for (size_t index = 2000; index < result.size(); ++index)
        {
            Assert::IsTrue(std::abs(result[index]) < 0.0002f);
        }
    }
};

} // namespace mirrie::tests
