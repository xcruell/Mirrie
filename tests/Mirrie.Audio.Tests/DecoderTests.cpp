#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <numbers>
#include <span>

#include "Analysis/SongAnalysis.h"
#include "AudioDecoder.h"
#include "SongMeasurement.h"
#include "TestSound.h"
#include "WaveFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

std::string BytesOf(const std::filesystem::path& file)
{
    std::ifstream stream{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{stream}, {}};
}

std::vector<float> ReadAll(AudioDecoder& decoder)
{
    std::vector<float> all;
    std::vector<float> piece(5000);
    for (size_t count = piece.size(); count == piece.size();)
    {
        count = decoder.Read(piece).Value();
        all.insert(all.end(), piece.begin(), piece.begin() + static_cast<ptrdiff_t>(count));
    }
    return all;
}

// A short file with one channel that always has the same value.
std::string MonoWaveFile(float value)
{
    std::string bytes = WaveFile(std::vector<float>(2000, value), SoundRate);
    // The number of channels and the bytes of each frame.
    bytes[22] = 1;
    bytes[32] = 2;
    return bytes;
}

// How far the samples are away from the tones of MadeSound at most. They start at this moment.
float DistanceFromTones(std::span<const float> samples, int rate, double start)
{
    float largest = 0;
    for (size_t frame = 0; frame < samples.size() / 2; ++frame)
    {
        const double angle = (start + static_cast<double>(frame) / rate) * 2 * std::numbers::pi;
        largest = std::max(
            {largest, std::abs(samples[frame * 2] - 0.5f * static_cast<float>(std::sin(441 * angle))),
             std::abs(samples[frame * 2 + 1] - 0.4f * static_cast<float>(std::sin(662 * angle)))});
    }
    return largest;
}

} // namespace

TEST_CLASS(DecoderTests)
{
public:
    TEST_METHOD(SamplesArriveUnchanged)
    {
        TestSound sound{3};
        sound.AddSine(0, 3, 440, 0.5);
        const std::string bytes = WaveFile(sound.Samples(), SoundRate);
        const auto file = m_folder.Save(L"sine \u00FC\u4E2D.wav", bytes);
        {
            AudioDecoder decoder = AudioDecoder::Open(file, SoundRate).Value();
            Assert::AreEqual(int64_t{3} * SoundRate, decoder.Length());
            const std::vector<float> read = ReadAll(decoder);
            Assert::AreEqual(sound.Samples().size(), read.size());
            float largest = 0;
            for (size_t index = 0; index < read.size(); ++index)
            {
                largest = std::max(largest, std::abs(sound.Samples()[index] - read[index]));
            }
            Assert::IsTrue(largest < 0.0002f);
        }
        Assert::IsTrue(BytesOf(file) == bytes, L"The file has to stay as it is.");
    }

    TEST_METHOD(OtherRatesAreConverted)
    {
        TestSound sound{2};
        sound.AddSine(0, 2, 440, 0.5);
        AudioDecoder decoder =
            AudioDecoder::Open(m_folder.Save(L"cd.wav", WaveFile(sound.Samples(), 44100)), 48000).Value();
        const double expected = sound.Samples().size() * 48000.0 / 44100;
        Assert::AreEqual(expected, static_cast<double>(ReadAll(decoder).size()), 500.0);
    }

    TEST_METHOD(JumpsLandOnTheFrame)
    {
        TestSound sound{4};
        sound.AddSweep(0, 4, 100, 4000, 0.5);
        AudioDecoder decoder =
            AudioDecoder::Open(m_folder.Save(L"sweep.wav", WaveFile(sound.Samples(), SoundRate)), SoundRate)
                .Value();
        for (const int64_t frame : {int64_t{100000}, int64_t{17}, int64_t{150001}})
        {
            Assert::IsFalse(decoder.JumpTo(frame).has_value());
            std::vector<float> samples(400);
            Assert::AreEqual(samples.size(), decoder.Read(samples).Value());
            for (size_t index = 0; index < samples.size(); ++index)
            {
                Assert::AreEqual(sound.Samples()[static_cast<size_t>(frame) * 2 + index], samples[index],
                                 0.0002f);
            }
        }
        Assert::IsFalse(decoder.JumpTo(int64_t{1} << 50).has_value());
        std::vector<float> samples(400);
        Assert::AreEqual(size_t{0}, decoder.Read(samples).Value());
    }

    // Encoders for MP3 add silence at both ends. Where one song passes into the next one, it must be gone.
    TEST_METHOD(SongsJoinWithoutAGap)
    {
        for (const wchar_t* ending : {L".mp3", L".ogg", L".flac"})
        {
            for (const int rate : {44100, 48000, 192000})
            {
                std::vector<float> both;
                for (const std::wstring half : {L"first", L"second"})
                {
                    AudioDecoder decoder =
                        AudioDecoder::Open(MadeSound((half + ending).c_str()), rate).Value();
                    const std::vector<float> samples = ReadAll(decoder);
                    Assert::AreEqual(static_cast<size_t>(rate) * 2, samples.size(), ending);
                    Assert::AreEqual(int64_t{rate}, decoder.Length(), ending);
                    both.insert(both.end(), samples.begin(), samples.end());
                }
                // Encoding changes sounds a little, most of all at a hard start and end. 0.2 seconds around
                // the middle tell whether anything is missing.
                const size_t part = static_cast<size_t>(rate) / 10 * 2;
                const std::span middle = std::span{both}.subspan(both.size() / 2 - part, part * 2);
                const float distance = DistanceFromTones(middle, rate, 0.9);
                const std::wstring result = std::format(L"{} at {}: {:.4f}", ending, rate, distance);
                Microsoft::VisualStudio::CppUnitTestFramework::Logger::WriteMessage(result.c_str());
                Assert::IsTrue(distance < 0.12f, result.c_str());
            }
        }
    }

    TEST_METHOD(JumpsAreExactInEveryFormat)
    {
        for (const wchar_t* name : {L"first.mp3", L"first.ogg", L"first.flac", L"plain.mp3"})
        {
            for (const int rate : {44100, 48000})
            {
                AudioDecoder decoder = AudioDecoder::Open(MadeSound(name), rate).Value();
                const std::vector<float> all = ReadAll(decoder);
                for (const int64_t frame : {int64_t{30000}, int64_t{17}, int64_t{41000}, int64_t{0}})
                {
                    Assert::IsFalse(decoder.JumpTo(frame).has_value(), name);
                    std::vector<float> samples(1200);
                    Assert::AreEqual(samples.size(), decoder.Read(samples).Value(), name);
                    float largest = 0;
                    for (size_t index = 0; index < samples.size(); ++index)
                    {
                        const float expected = all[static_cast<size_t>(frame) * 2 + index];
                        largest = std::max(largest, std::abs(expected - samples[index]));
                    }
                    Assert::IsTrue(largest < 0.002f, name);
                }
                Assert::IsFalse(decoder.JumpTo(decoder.Length()).has_value(), name);
                std::vector<float> samples(400);
                Assert::AreEqual(size_t{0}, decoder.Read(samples).Value(), name);
            }
        }
    }

    TEST_METHOD(ManySpeakersBecomeTwo)
    {
        AudioDecoder decoder = AudioDecoder::Open(MadeSound(L"surround.flac"), 48000).Value();
        const std::vector<float> samples = ReadAll(decoder);
        Assert::AreEqual(size_t{96000}, samples.size());
        float loudest = 0;
        for (size_t frame = 0; frame < samples.size() / 2; ++frame)
        {
            Assert::AreEqual(samples[frame * 2], samples[frame * 2 + 1]);
            loudest = std::max(loudest, samples[frame * 2]);
        }
        Assert::IsTrue(loudest > 0.1f && loudest < 0.5f);
        AudioDecoder one =
            AudioDecoder::Open(m_folder.Save(L"one.wav", MonoWaveFile(0.25f)), SoundRate).Value();
        std::vector<float> pair(2);
        Assert::AreEqual(size_t{2}, one.Read(pair).Value());
        Assert::IsTrue(std::abs(pair[0] - 0.25f) < 0.001f && pair[0] == pair[1]);
    }

    // The content counts, not the name.
    TEST_METHOD(WrongEndingsDoNotMatter)
    {
        for (const wchar_t* name : {L"first.mp3", L"first.ogg", L"first.flac"})
        {
            const auto file = m_folder.Save(L"song.wav", BytesOf(MadeSound(name)));
            Assert::AreEqual(int64_t{44100}, AudioDecoder::Open(file, 44100).Value().Length(), name);
        }
    }

    // A broken or prepared file may sound bad or be refused, but must not do any harm. AddressSanitizer
    // watches.
    TEST_METHOD(DamagedFilesDoNoHarm)
    {
        for (const std::wstring name :
             {L"first.mp3", L"first.ogg", L"first.flac", L"plain.mp3", L"surround.flac"})
        {
            const std::string whole = BytesOf(MadeSound(name.c_str()));
            uint32_t random = 7;
            const auto next = [&random] { return random = random * 1664525 + 1013904223, random >> 8; };
            for (int round = 0; round < 60; ++round)
            {
                std::string bytes = whole;
                // The beginning tells how everything else is to be read, so it gets most of the damage.
                const size_t reach = round % 3 == 0 ? bytes.size() : std::min<size_t>(bytes.size(), 5000);
                for (int hit = 0; hit < 1 + round % 12; ++hit)
                {
                    bytes[next() % reach] = static_cast<char>(next());
                }
                if (round % 5 == 0)
                {
                    bytes.resize(next() % bytes.size());
                }
                auto opened = AudioDecoder::Open(m_folder.Save((L"damaged " + name).c_str(), bytes), 48000);
                if (!opened.HasValue())
                {
                    continue;
                }
                AudioDecoder decoder = std::move(opened).Value();
                std::vector<float> samples(20000);
                for (const int64_t place : {int64_t{0}, decoder.Length() / 2, decoder.Length() - 100})
                {
                    if (!decoder.JumpTo(place))
                    {
                        (void)decoder.Read(samples).HasValue();
                    }
                }
            }
        }
    }

    TEST_METHOD(UnreadableFilesAreReported)
    {
        using slipway::FileErrorKind;
        Assert::IsFalse(AudioDecoder::Open(m_folder.Path() / L"missing.mp3", SoundRate).HasValue());
        for (const wchar_t* name : {L"empty.mp3", L"empty.wav", L"empty.m4a"})
        {
            Assert::IsFalse(AudioDecoder::Open(m_folder.Save(name, {}), SoundRate).HasValue(), name);
        }
        std::string garbage;
        for (int index = 0; index < 50000; ++index)
        {
            garbage += static_cast<char>(index * 7919 >> 5);
        }
        for (const wchar_t* name : {L"garbage.wav", L"garbage.m4a", L"garbage.flac"})
        {
            Assert::IsFalse(AudioDecoder::Open(m_folder.Save(name, garbage), SoundRate).HasValue(), name);
        }
    }

    // A download that broke off, or a header that lies: what is there can be heard.
    TEST_METHOD(CutOffFilesEndEarly)
    {
        TestSound sound{2};
        sound.AddSine(0, 2, 440, 0.5);
        std::string bytes = WaveFile(sound.Samples(), SoundRate);
        bytes.resize(bytes.size() / 2);
        auto opened = AudioDecoder::Open(m_folder.Save(L"cut.wav", bytes), SoundRate);
        if (opened.HasValue())
        {
            AudioDecoder decoder = std::move(opened).Value();
            const size_t count = ReadAll(decoder).size();
            Assert::IsTrue(count <= sound.Samples().size() / 2 + 2);
        }
    }

    TEST_METHOD(SongIsMeasured)
    {
        const auto file =
            m_folder.Save(L"drop.wav", WaveFile(TestSound::SongWithDrop(30, 15).Samples(), SoundRate));
        const SongAnalysis song{MeasureSong(file).Value()};
        Assert::AreEqual(size_t{1}, song.Drops().size());
        Assert::AreEqual(15.0, song.Drops()[0], 0.3);
        std::stop_source stop;
        stop.request_stop();
        Assert::IsTrue(MeasureSong(file, stop.get_token()).Value().empty());
    }

private:
    TestFolder m_folder{L"Decoder"};
};

} // namespace mirrie::tests
