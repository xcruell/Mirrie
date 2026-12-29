#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>

#include "Analysis/LiveFeatures.h"
#include "Rerendering.h"
#include "SoundTrack.h"
#include "Styles/Director.h"
#include "TestSound.h"
#include "VideoFile.h"
#include "WaveFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

constexpr PictureSize Size{256, 144};

const std::vector<MusicFeatures>& Music()
{
    static const std::vector<MusicFeatures> music = [] {
        std::vector<MusicFeatures> features;
        FeatureExtractor extractor{SoundRate};
        LiveFeatures live;
        extractor.Push(TestSound::SongWithDrop(6, 3).Samples(),
                       [&](const SoundFrame& frame) { features.push_back(live.Next(frame)); });
        return features;
    }();
    return music;
}

// Shows pictures like the window does.
class Show
{
public:
    explicit Show(StyleId style) : m_graphics{GraphicsDevice::Create()}, m_renderer{m_graphics}
    {
        m_renderer.SetSize(Size);
        m_renderer.SetGuarded(true);
        m_director.emplace(Variation{.style = style, .seed = 7, .mixing = Mixing::Never},
                           Direction{.changesStyle = false});
    }

    RecordedStep Next()
    {
        const auto second = static_cast<double>(m_step) / StepsPerSecond;
        const MusicFeatures& music =
            Music()[std::min(static_cast<size_t>(second * FeaturesPerSecond), Music().size() - 1)];
        const StageValues values = m_director->Step(music);
        m_renderer.Step(m_director->Style(), values, music);
        m_renderer.Show(nullptr, Size, values, 1, 1.0f / StepsPerSecond);
        ++m_step;
        return {.style = m_director->Style(),
                .values = values,
                .music = music,
                .innerSize = Size,
                .shownSize = Size};
    }

    [[nodiscard]] double Seconds() const
    {
        return static_cast<double>(m_step) / StepsPerSecond;
    }

    [[nodiscard]] int64_t Step() const
    {
        return m_step;
    }

    [[nodiscard]] VisualRenderer& Renderer()
    {
        return m_renderer;
    }

    [[nodiscard]] const GraphicsDevice& Graphics() const
    {
        return m_graphics;
    }

    VideoFrame Film()
    {
        VideoFrames frames{m_graphics, Size};
        m_renderer.Film(frames, 0);
        return frames.Take(true).value();
    }

private:
    GraphicsDevice m_graphics;
    VisualRenderer m_renderer;
    std::optional<Director> m_director;
    int64_t m_step{};
};

double Difference(const VideoFrame& one, const VideoFrame& other)
{
    double sum = 0;
    for (size_t index = 0; index < one.pixels.size(); ++index)
    {
        sum += std::abs(std::to_integer<int>(one.pixels[index]) - std::to_integer<int>(other.pixels[index]));
    }
    return sum / static_cast<double>(one.pixels.size());
}

wil::com_ptr<IMFSourceReader> OpenReader(const std::filesystem::path& file)
{
    wil::com_ptr<IMFSourceReader> reader;
    THROW_IF_FAILED(MFCreateSourceReaderFromURL(file.c_str(), nullptr, reader.put()));
    return reader;
}

int CountFrames(const std::filesystem::path& file)
{
    const auto reader = OpenReader(file);
    int count = 0;
    for (DWORD flags = 0; (flags & MF_SOURCE_READERF_ENDOFSTREAM) == 0;)
    {
        wil::com_ptr<IMFSample> sample;
        THROW_IF_FAILED(reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0,
                                           nullptr, &flags, nullptr, sample.put()));
        count += sample ? 1 : 0;
    }
    return count;
}

} // namespace

TEST_CLASS(VideoTests)
{
public:
    TEST_METHOD(VideoFollowsTheMusicAndNotTheScreen)
    {
        VideoTimeline timeline;
        Assert::IsTrue(timeline.Pass({1, 10, true}, 0));
        Assert::AreEqual(0.0, timeline.Seconds());
        // The pictures tremble, the music does not.
        Assert::IsFalse(timeline.Pass({1, 10.02, true}, 0.012));
        Assert::IsFalse(timeline.Pass({1, 10.03, true}, 0.021));
        Assert::AreEqual(0.03, timeline.Seconds(), 1e-9);
        // A jump, a pause and another song.
        Assert::IsTrue(timeline.Pass({1, 50, true}, 0.01));
        Assert::AreEqual(0.04, timeline.Seconds(), 1e-9);
        Assert::IsTrue(timeline.Pass({1, 50.01, false}, 0.01));
        Assert::IsFalse(timeline.Pass({1, 50.01, false}, 0.01));
        Assert::IsTrue(timeline.Pass({2, 0, true}, 0.01));
        Assert::AreEqual(0.07, timeline.Seconds(), 1e-9);
    }

    TEST_METHOD(VideoGetsEachFrameOnce)
    {
        VideoTimeline timeline;
        // A little slower than 60 pictures a second, and never quite even.
        int64_t expected = 0;
        for (int picture = 0; picture < 600; ++picture)
        {
            const double place = 3 + picture / 59.94 + (picture % 3) * 0.002;
            (void)timeline.Pass({1, place, true}, 1 / 59.94);
            if (const std::optional<int64_t> frame = timeline.NextFrame())
            {
                Assert::IsTrue(*frame == expected || *frame == expected + 1);
                expected = *frame + 1;
            }
        }
        Assert::AreEqual(600.0, static_cast<double>(expected), 2.0);
    }

    TEST_METHOD(VideoHasAFrameForEachStep)
    {
        VideoTimeline timeline;
        int64_t last = -1;
        for (int picture = 0; picture < 300; ++picture)
        {
            // The song is somewhere between two steps, and the screen has another pace.
            const double place = 1000.5 + picture;
            (void)timeline.Pass({1, place / StepsPerSecond, true}, 1.0 / 58);
            const int64_t frame = timeline.FrameOf(1001 + picture, place);
            Assert::AreEqual(last < 0 ? frame : last + 1, frame);
            last = frame;
        }
    }

    TEST_METHOD(SoundTrackPlaysPartsAndSilence)
    {
        const TestFolder folder{L"sound-track"};
        std::vector<float> rising(size_t{SoundTrack::FrameRate} * 2);
        for (size_t index = 0; index < rising.size(); ++index)
        {
            rising[index] = static_cast<float>(index / 2) / SoundTrack::FrameRate;
        }
        const auto song = folder.Save(L"rising.wav", WaveFile(rising, SoundTrack::FrameRate));
        SoundTrack track;
        track.Add({.videoSeconds = 0, .song = song, .songSeconds = 0.5});
        track.Add({.videoSeconds = 0.25});
        track.Add({.videoSeconds = 0.5, .song = song, .songSeconds = 0.1});
        std::vector<float> heard(size_t{SoundTrack::FrameRate} * 2);
        Assert::IsFalse(track.Read(heard).has_value());
        const auto at = [&heard](double seconds) {
            return heard[static_cast<size_t>(seconds * SoundTrack::FrameRate) * 2];
        };
        Assert::AreEqual(0.6f, at(0.1), 0.001f);
        Assert::AreEqual(0.0f, at(0.3));
        Assert::AreEqual(0.2f, at(0.6), 0.001f);
        // The song is as long as a second.
        Assert::AreEqual(0.6f, at(0.999), 0.002f);
    }

    TEST_METHOD(ReplayedPicturesAreTheSame)
    {
        for (const Style& style : AllStyles())
        {
            Show show{style.id};
            for (int step = 0; step < 90; ++step)
            {
                (void)show.Next();
            }
            RendererState state;
            StateCarrier taking = StateCarrier::Taking(show.Graphics(), state);
            show.Renderer().Carry(taking);

            const GraphicsDevice other = GraphicsDevice::Create();
            VisualRenderer again{other};
            again.SetSize(Size);
            again.SetGuarded(true);
            StateCarrier giving = StateCarrier::Giving(other, state);
            again.Carry(giving);
            for (int step = 0; step < 60; ++step)
            {
                const RecordedStep recorded = show.Next();
                again.Step(recorded.style, recorded.values, recorded.music);
                again.Show(nullptr, Size, recorded.values, 1, 1.0f / StepsPerSecond);
            }
            VideoFrames frames{other, Size};
            again.Film(frames, 0);
            const double difference = Difference(show.Film(), frames.Take(true).value());
            Assert::IsTrue(difference < 0.05, std::format(L"{}: {}", style.name, difference).c_str());
        }
    }

    TEST_METHOD(RecordingBecomesTwoVideos)
    {
        THROW_IF_FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        const auto end = wil::scope_exit([] { LOG_IF_FAILED(MFShutdown()); });
        const TestFolder folder{L"video"};
        const auto song =
            folder.Save(L"song.wav", WaveFile(TestSound::SongWithDrop(6, 3).Samples(), SoundRate));
        Show show{StyleId::Growth};
        for (int step = 0; step < 30; ++step)
        {
            (void)show.Next();
        }
        LiveRecording live{folder.Path() / L"live.mp4", show.Renderer(), show.Graphics(), Size};
        for (int step = 0; step < 90; ++step)
        {
            const auto place = static_cast<double>(show.Step());
            live.Pass({1, show.Seconds(), true}, 1.0 / StepsPerSecond, song);
            const int64_t number = show.Step();
            live.Keep(show.Next(), number, place);
            live.Film(show.Renderer());
        }
        const Recording recording = live.Finish();
        Assert::AreEqual(size_t{90}, recording.steps.size());
        Assert::AreEqual(int64_t{90}, recording.frames);
        double done = 0;
        Assert::IsTrue(RenderAgain(recording, folder.Path() / L"again.mp4",
                                   [&done](double share) { done = share; }, {}));
        Assert::AreEqual(1.0, done);
        // Live, a slow encoder may have left out some.
        const int liveFrames = CountFrames(recording.file);
        Assert::IsTrue(liveFrames > 10 && liveFrames <= 90, std::to_wstring(liveFrames).c_str());
        Assert::AreEqual(90, CountFrames(folder.Path() / L"again.mp4"));
    }

    TEST_METHOD(VideoNeverReplacesAFile)
    {
        const TestFolder folder{L"video-exists"};
        const auto file = folder.Save(L"mine.mp4", "precious");
        VideoWriter writer{file, Size};
        try
        {
            writer.Finish(0);
            Assert::Fail(L"The file exists.");
        }
        catch (const wil::ResultException& error)
        {
            Assert::AreEqual(HRESULT_FROM_WIN32(ERROR_FILE_EXISTS), error.GetErrorCode());
        }
        Assert::AreEqual(uintmax_t{8}, std::filesystem::file_size(file));
    }

    TEST_METHOD(VideoSizeIsEvenAndNotTooLarge)
    {
        Assert::IsTrue(VideoSizeFor({1920, 1080}) == PictureSize{1920, 1080});
        Assert::IsTrue(VideoSizeFor({1283, 721}) == PictureSize{1282, 720});
        const PictureSize large = VideoSizeFor({7680, 2160});
        Assert::IsTrue(large.width == 4096 && large.height == 1152);
    }
};

} // namespace mirrie::tests
