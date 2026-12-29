#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>

#include "Analysis/BeatTracker.h"
#include "Analysis/FeatureExtractor.h"
#include "Analysis/LiveFeatures.h"
#include "Analysis/SongAnalysis.h"
#include "TestSound.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

std::vector<SoundFrame> Measure(const TestSound& sound, int frameRate = SoundRate)
{
    std::vector<SoundFrame> frames;
    FeatureExtractor extractor{frameRate};
    // In uneven pieces, as a decoder delivers them.
    const std::span<const float> samples{sound.Samples()};
    for (size_t start = 0; start < samples.size(); start += 2306)
    {
        extractor.Push(samples.subspan(start, std::min<size_t>(2306, samples.size() - start)),
                       [&](const SoundFrame& frame) { frames.push_back(frame); });
    }
    return frames;
}

std::vector<MusicFeatures> Listen(const std::vector<SoundFrame>& frames)
{
    LiveFeatures live;
    std::vector<MusicFeatures> features;
    std::ranges::transform(frames, std::back_inserter(features),
                           [&](const SoundFrame& frame) { return live.Next(frame); });
    return features;
}

TestSound Clicks(double seconds, double tempo)
{
    TestSound sound{seconds};
    for (double time = 0.3; time < seconds; time += 60 / tempo)
    {
        sound.AddKick(time, 0.5);
    }
    return sound;
}

int CountOnsets(const std::vector<MusicFeatures>& features, float MusicFeatures::* onset)
{
    int count = 0;
    for (size_t index = 1; index < features.size(); ++index)
    {
        count += features[index].*onset > 0.15f && features[index - 1].*onset <= 0.15f ? 1 : 0;
    }
    return count;
}

} // namespace

TEST_CLASS(AnalysisTests)
{
public:
    TEST_METHOD(MeasuresOneHundredTimesASecond)
    {
        TestSound sound{3};
        sound.AddSine(0, 3, 1000, 1);
        for (const int frameRate : {44100, 48000, 96000})
        {
            const std::vector<SoundFrame> frames = Measure(sound, frameRate);
            const double seconds = 3.0 * SoundRate / frameRate;
            Assert::AreEqual(seconds * FeaturesPerSecond, static_cast<double>(frames.size()), 4.0);
        }
        Assert::AreEqual(0.0f, Measure(sound)[150].loudness, 0.3f);
    }

    TEST_METHOD(SweepWandersThroughTheBands)
    {
        TestSound sound{8};
        sound.AddSweep(0, 8, 40, 14000, 0.4);
        const std::vector<SoundFrame> frames = Measure(sound);
        int last = 0;
        for (size_t index = 20; index < 780; ++index)
        {
            const auto& spectrum = frames[index].spectrum;
            const auto loudest = static_cast<int>(std::ranges::max_element(spectrum) - spectrum.begin());
            Assert::IsTrue(loudest >= last - 1, std::format(L"Back to {} at {}", loudest, index).c_str());
            last = std::max(last, loudest);
        }
        Assert::IsTrue(last >= 29);
        const auto strongest = [&](size_t index) {
            return std::ranges::max_element(frames[index].bands) - frames[index].bands.begin();
        };
        Assert::AreEqual<ptrdiff_t>(0, strongest(60));
        Assert::AreEqual<ptrdiff_t>(1, strongest(400));
        Assert::AreEqual<ptrdiff_t>(2, strongest(740));
        Assert::IsTrue(frames[60].brightness < frames[400].brightness &&
                       frames[400].brightness < frames[740].brightness);
    }

    TEST_METHOD(KnowsPitchClasses)
    {
        TestSound sound{1};
        sound.AddSine(0, 1, 440, 0.3);
        const auto pitches = Measure(sound)[50].pitches;
        Assert::AreEqual<ptrdiff_t>(9, std::ranges::max_element(pitches) - pitches.begin(), L"A");
    }

    TEST_METHOD(FindsTempoOfClicks)
    {
        for (const double tempo : {92.0, 120.0, 128.0, 174.0})
        {
            const SongAnalysis song{Measure(Clicks(30, tempo))};
            const MusicFeatures features = song.At(15);
            Assert::AreEqual(tempo, static_cast<double>(features.tempo), 0.5, L"Whole song");
            Assert::IsTrue(features.beatConfidence > 0.7f, std::to_wstring(features.beatConfidence).c_str());
            const MusicFeatures live = Listen(Measure(Clicks(30, tempo))).back();
            Assert::AreEqual(tempo, static_cast<double>(live.tempo), 1.0, L"Live");
        }
    }

    TEST_METHOD(BeatStartsWithTheClick)
    {
        const std::vector<SoundFrame> frames = Measure(Clicks(30, 120));
        const SongAnalysis song{frames};
        const std::vector<MusicFeatures> live = Listen(frames);
        for (double time = 14.3; time < 25; time += 0.5)
        {
            for (const double beat : {song.At(time).beat, live[static_cast<size_t>(time * 100)].beat})
            {
                const double off = std::abs(beat - std::round(beat));
                Assert::IsTrue(off < 0.08, std::format(L"{} at {}", beat, time).c_str());
            }
        }
        for (size_t index = 1; index < live.size(); ++index)
        {
            Assert::IsTrue(live[index].beat >= live[index - 1].beat, L"Never goes back");
        }
    }

    TEST_METHOD(NoBeatInNoiseAndTones)
    {
        TestSound noise{30};
        noise.AddNoise(0, 30, 0.3);
        const float inNoise = SongAnalysis{Measure(noise)}.At(15).beatConfidence;
        Assert::IsTrue(inNoise < 0.3f, std::to_wstring(inNoise).c_str());
        TestSound tone{30};
        tone.AddSine(0, 30, 300, 0.3);
        Assert::IsTrue(SongAnalysis{Measure(tone)}.At(15).beatConfidence < 0.3f);
        Assert::AreEqual(0.0f, FindBeats(std::vector<float>(3000)).tempo);
        Assert::AreEqual(0.0f, FindBeats(std::vector<float>(20, 1.0f)).tempo, L"Too short");
    }

    TEST_METHOD(TellsStrokesApart)
    {
        TestSound sound{10.2};
        for (int number = 0; number < 20; ++number)
        {
            sound.AddKick(0.3 + number * 0.5, 0.5);
            sound.AddHat(0.55 + number * 0.5, 0.3);
        }
        const std::vector<MusicFeatures> features = Listen(Measure(sound));
        Assert::AreEqual(20, CountOnsets(features, &MusicFeatures::lowOnset), L"Kicks");
        // Until the first hats, nobody knows how loud high tones can be in this song.
        const std::vector<MusicFeatures> later{features.begin() + 230, features.end()};
        Assert::AreEqual(16, CountOnsets(later, &MusicFeatures::highOnset), L"Hats");
    }

    TEST_METHOD(FindsTheDrop)
    {
        const std::vector<SoundFrame> frames = Measure(TestSound::SongWithDrop(60, 32));
        const SongAnalysis song{frames};
        Assert::AreEqual<size_t>(1, song.Drops().size());
        Assert::AreEqual(32.0, song.Drops()[0], 0.1);
        Assert::AreEqual(5.0f, song.At(27).secondsToDrop, 0.1f);
        Assert::IsTrue(song.At(27).course == Course::BuildUp);
        Assert::IsTrue(song.At(31).buildUp > song.At(25).buildUp);
        Assert::IsTrue(song.At(32.2).drop > 0.8f && song.At(31.8).drop == 0);
        Assert::IsTrue(song.At(45).course == Course::Climax && song.At(10).course == Course::Calm);
        Assert::IsTrue(song.At(45).intensity > song.At(10).intensity + 0.5f);
        // Live, it is noticed as soon as it is there.
        const std::vector<MusicFeatures> live = Listen(frames);
        const auto found =
            std::ranges::find_if(live, [](const MusicFeatures& one) { return one.drop > 0.9f; });
        Assert::AreEqual(32.0, static_cast<double>(found - live.begin()) / 100, 0.6);
    }

    TEST_METHOD(VolumeDoesNotMatter)
    {
        TestSound sound = TestSound::SongWithDrop(40, 20);
        const SongAnalysis loud{Measure(sound)};
        const std::vector<MusicFeatures> loudLive = Listen(Measure(sound));
        sound.Scale(0.1);
        const SongAnalysis quiet{Measure(sound)};
        const std::vector<MusicFeatures> quietLive = Listen(Measure(sound));
        for (double time = 5; time < 38; time += 0.37)
        {
            const auto index = static_cast<size_t>(time * 100);
            for (const auto value : {&MusicFeatures::bass, &MusicFeatures::high, &MusicFeatures::loudness,
                                     &MusicFeatures::lowOnset, &MusicFeatures::intensity})
            {
                Assert::AreEqual(loud.At(time).*value, quiet.At(time).*value, 0.02f, L"Whole song");
                Assert::AreEqual(loudLive[index].*value, quietLive[index].*value, 0.05f, L"Live");
            }
        }
    }

    TEST_METHOD(SilenceStaysCalm)
    {
        TestSound sound{20};
        // The noise of a bad recording.
        sound.AddNoise(0, 20, 0.0002);
        const std::vector<SoundFrame> frames = Measure(sound);
        const std::vector<MusicFeatures> live = Listen(frames);
        const SongAnalysis song{frames};
        for (size_t index = 0; index < live.size(); ++index)
        {
            for (const MusicFeatures& features : {live[index], song.At(static_cast<double>(index) / 100)})
            {
                Assert::IsTrue(features.bass < 0.01f && features.high < 0.01f && features.loudness < 0.01f);
                Assert::IsTrue(features.lowOnset < 0.01f && features.highOnset < 0.01f && features.drop == 0);
            }
        }
        Assert::AreEqual(0.0f, SongAnalysis{{}}.At(3).loudness);
    }

    TEST_METHOD(DamagedSamplesDoNotSpread)
    {
        FeatureExtractor extractor{SoundRate};
        std::vector<float> samples(SoundRate, 0.1f);
        samples[5000] = std::numeric_limits<float>::quiet_NaN();
        samples[9000] = std::numeric_limits<float>::infinity();
        samples[9100] = 1e30f;
        extractor.Push(samples, [](const SoundFrame& frame) {
            Assert::IsTrue(std::isfinite(frame.loudness) && frame.loudness < 20);
            Assert::IsTrue(
                std::ranges::all_of(frame.spectrum, [](float value) { return std::isfinite(value); }));
        });
    }

    TEST_METHOD(ValuesDoNotTremble)
    {
        TestSound sound{6};
        sound.AddSine(0, 6, 60, 0.3);
        sound.AddSine(0, 6, 900, 0.2);
        const std::vector<MusicFeatures> features = Listen(Measure(sound));
        for (size_t index = 300; index < features.size() - 5; ++index)
        {
            Assert::AreEqual(features[index].bass, features[index - 1].bass, 0.01f);
            Assert::AreEqual(features[index].loudness, features[index - 1].loudness, 0.01f);
            Assert::IsTrue(features[index].lowOnset < 0.05f);
        }
    }
};

} // namespace mirrie::tests
