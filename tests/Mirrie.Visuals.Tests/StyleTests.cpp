#include <CppUnitTest.h>

#include <cmath>
#include <format>
#include <span>

#include "Analysis/LiveFeatures.h"
#include "Analysis/MusicFollower.h"
#include "FlashCheck.h"
#include "OffscreenPicture.h"
#include "Styles/Director.h"
#include "Styles/Effects.h"
#include "TestSound.h"
#include "VisualRenderer.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

constexpr PictureSize Size{256, 144};

std::vector<MusicFeatures> Listen(const TestSound& sound)
{
    std::vector<MusicFeatures> features;
    FeatureExtractor extractor{SoundRate};
    LiveFeatures live;
    extractor.Push(sound.Samples(), [&](const SoundFrame& frame) { features.push_back(live.Next(frame)); });
    return features;
}

// A minute that begins quietly, drops, and is followed by noise and silence.
const std::vector<MusicFeatures>& Music()
{
    static const std::vector<MusicFeatures> music = [] {
        std::vector<MusicFeatures> all = Listen(TestSound::SongWithDrop(40, 20));
        TestSound rest{20};
        rest.AddNoise(0, 10, 0.4);
        const std::vector<MusicFeatures> last = Listen(rest);
        all.insert(all.end(), last.begin(), last.end());
        return all;
    }();
    return music;
}

struct Look
{
    double light{};
    double spread{};
};

Look Describe(const std::vector<uint32_t>& picture)
{
    double sum = 0;
    double squares = 0;
    for (const uint32_t pixel : picture)
    {
        const double light = ((pixel & 0xFF) + (pixel >> 8 & 0xFF) + (pixel >> 16 & 0xFF)) / 765.0;
        sum += light;
        squares += light * light;
    }
    const double count = static_cast<double>(picture.size());
    return {sum / count, std::sqrt(std::max(squares / count - sum / count * sum / count, 0.0))};
}

double Difference(const std::vector<uint32_t>& left, const std::vector<uint32_t>& right)
{
    int64_t sum = 0;
    for (size_t index = 0; index < left.size(); ++index)
    {
        for (int shift = 0; shift < 24; shift += 8)
        {
            sum += std::abs(static_cast<int>(left[index] >> shift & 0xFF) -
                            static_cast<int>(right[index] >> shift & 0xFF));
        }
    }
    return static_cast<double>(sum) / (static_cast<double>(left.size()) * 765);
}

// Calls use with the step and the picture for each picture that isWanted.
template <typename IsWanted, typename Use>
void Draw(const Variation& variation, int steps, IsWanted isWanted, Use use, const Effects& effects = {})
{
    const GraphicsDevice graphics = GraphicsDevice::Create();
    VisualRenderer renderer{graphics};
    renderer.SetSize(Size);
    const OffscreenPicture picture{graphics, Size};
    const auto rules = StyleWith(variation.style).createRules(variation.seed);
    for (int step = 0; step < steps; ++step)
    {
        const std::vector<MusicFeatures>& music = Music();
        const MusicFeatures& now =
            music[static_cast<size_t>(step) * FeaturesPerSecond / StepsPerSecond % music.size()];
        StageValues values = rules->Step(now, variation.trip);
        effects.ApplyTo(values);
        renderer.Step(variation.style, values, now);
        renderer.Show(picture.Target(), Size, values, 1, 1.0f / StepsPerSecond);
        if (isWanted(step))
        {
            use(step, picture.Read());
        }
    }
}

} // namespace

TEST_CLASS(StyleTests)
{
public:
    static void PicturesStayAliveForMinutes(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            std::vector<std::vector<uint32_t>> pictures;
            Draw(
                {style.id, 7, 0.8f}, 4 * 60 * StepsPerSecond, [](int step) { return step % 150 == 149; },
                [&](int step, std::vector<uint32_t> picture) {
                    const Look look = Describe(picture);
                    const std::wstring place =
                        std::format(L"{} after {} s: light {:.3f}, spread {:.3f}", style.name,
                                    step / StepsPerSecond, look.light, look.spread);
                    Assert::IsTrue(look.light > 0.02 && look.light < 0.9, place.c_str());
                    Assert::IsTrue(look.spread > 0.02, place.c_str());
                    for (const auto& earlier : pictures)
                    {
                        Assert::IsTrue(Difference(earlier, picture) > 0.01, (place + L" repeats").c_str());
                    }
                    pictures.push_back(std::move(picture));
                });
        }
    }

    static void SameInputLeadsToTheSamePicture(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            const auto last = [&](uint64_t seed) {
                std::vector<uint32_t> result;
                Draw(
                    {style.id, seed, 0.5f}, 25 * StepsPerSecond,
                    [](int step) { return step == 25 * StepsPerSecond - 1; },
                    [&](int, std::vector<uint32_t> picture) { result = std::move(picture); });
                return result;
            };
            const std::vector<uint32_t> first = last(3);
            Assert::IsTrue(first == last(3), style.name);
            Assert::IsTrue(Difference(first, last(4)) > 0.02, style.name);
        }
    }

    // On its way to a step, the picture lies between both steps, and it arrives exactly there.
    static void PicturesBetweenStepsFitIn(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            const auto show = [&](int steps, float share) {
                const GraphicsDevice graphics = GraphicsDevice::Create();
                VisualRenderer renderer{graphics};
                renderer.SetSize(Size);
                renderer.SetGuarded(false);
                const OffscreenPicture picture{graphics, Size};
                const auto rules = style.createRules(5);
                StageValues values;
                for (int step = 0; step < steps; ++step)
                {
                    const MusicFeatures& now = Music()[static_cast<size_t>(step)];
                    values = rules->Step(now, 0.5f);
                    renderer.Step(style.id, values, now);
                }
                renderer.Show(picture.Target(), Size, rules->Between(values, share), share,
                              1.0f / StepsPerSecond);
                return picture.Read();
            };
            constexpr int Steps = 200;
            const auto before = show(Steps - 1, 1);
            const auto last = show(Steps, 1);
            const double step = Difference(before, last);
            const auto middle = show(Steps, 0.5f);
            const auto end = show(Steps, 0.98f);
            const std::wstring result =
                std::format(L"{}: step {:.4f}, middle {:.4f} and {:.4f}, end {:.4f}", style.name, step,
                            Difference(before, middle), Difference(middle, last), Difference(end, last));
            Microsoft::VisualStudio::CppUnitTestFramework::Logger::WriteMessage(result.c_str());
            Assert::IsTrue(Difference(before, middle) < step * 1.05, result.c_str());
            Assert::IsTrue(Difference(middle, last) < step * 1.05, result.c_str());
            Assert::IsTrue(Difference(end, last) < step * 0.35, result.c_str());
        }
    }

    // Every style works on the picture of every other one at some time, and they take over from each other.
    static void MixedAndChangingStylesStayAlive(std::span<const Style> styles)
    {
        const GraphicsDevice graphics = GraphicsDevice::Create();
        VisualRenderer renderer{graphics};
        renderer.SetSize(Size);
        const OffscreenPicture picture{graphics, Size};
        Director director{{.style = styles.front().id, .mixing = Mixing::Never}, {.changesStyle = false}};
        int step = 0;
        for (const Style& style : styles)
        {
            for (const Style& companion : AllStyles())
            {
                director.Follow({.style = style.id,
                                 .seed = 4,
                                 .trip = 0.9f,
                                 .mixing = Mixing::Chosen,
                                 .companion = companion.id});
                for (int end = step + 7 * StepsPerSecond; step < end; ++step)
                {
                    const MusicFeatures& now = Music()[static_cast<size_t>(step) * FeaturesPerSecond /
                                                       StepsPerSecond % Music().size()];
                    const StageValues values = director.Step(now);
                    renderer.Step(director.Style(), values, now);
                    renderer.Show(picture.Target(), Size, values, 1, 1.0f / StepsPerSecond);
                    // At the very start, the picture still comes out of the dark.
                    if (step % 60 == 30 && step > 2 * StepsPerSecond)
                    {
                        const Look look = Describe(picture.Read());
                        const std::wstring place =
                            std::format(L"{} + {}: light {:.3f}, spread {:.3f}", style.name, companion.name,
                                        look.light, look.spread);
                        Assert::IsTrue(look.light > 0.015 && look.light < 0.92, place.c_str());
                        Assert::IsTrue(look.spread > 0.015, place.c_str());
                    }
                }
            }
        }
    }

    static void EachEffectChangesThePicture(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            // Rays come and go with the music, so one moment alone says little.
            const auto draw = [&](const Effects& effects) {
                std::vector<std::vector<uint32_t>> pictures;
                Draw(
                    {style.id, 3, 0.5f}, 30 * StepsPerSecond,
                    [](int step) { return step >= 12 * StepsPerSecond && step % 60 == 59; },
                    [&](int, std::vector<uint32_t> picture) { pictures.push_back(std::move(picture)); },
                    effects);
                return pictures;
            };
            const auto usual = draw({});
            const auto largest = [&](const Effects& effects) {
                const auto others = draw(effects);
                double difference = 0;
                for (size_t index = 0; index < usual.size(); ++index)
                {
                    difference = std::max(difference, Difference(usual[index], others[index]));
                }
                return difference;
            };
            Assert::IsTrue(largest({.glow = 0}) > 0.001, style.name);
            Assert::IsTrue(largest({.rays = 0}) > 0.001, style.name);
            Assert::IsTrue(largest({.particles = 0}) > 0.001, style.name);
        }
    }

    static void StylesDoNotFlash(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            FlashCheck check{Size, StepsPerSecond};
            Draw(
                {style.id, 11, Variation::WildestTrip}, 60 * StepsPerSecond, [](int) { return true; },
                [&](int, const std::vector<uint32_t>& picture) { check.Add(picture); },
                {.glow = Effects::Most, .rays = Effects::Most, .particles = Effects::Most});
            Assert::IsTrue(check.WorstShare() <= 0.25,
                           std::format(L"{}: {:.2f}", style.name, check.WorstShare()).c_str());
        }
    }

    // What one sees after the last sound must not look like a still picture.
    static void PicturesMoveWithoutMusic(std::span<const Style> styles)
    {
        for (const Style& style : styles)
        {
            const GraphicsDevice graphics = GraphicsDevice::Create();
            VisualRenderer renderer{graphics};
            renderer.SetSize(Size);
            const OffscreenPicture picture{graphics, Size};
            const auto rules = style.createRules(7);
            MusicFollower follower;
            constexpr int Start = 12 * StepsPerSecond;
            std::vector<uint32_t> before;
            for (int step = 0; step < 20 * StepsPerSecond; ++step)
            {
                const MusicFeatures now = follower.Rest();
                const StageValues values = rules->Step(now, 0.5f);
                renderer.Step(style.id, values, now);
                if (step >= Start && step % StepsPerSecond == 0)
                {
                    renderer.Show(picture.Target(), Size, values, 1, 1.0f / StepsPerSecond);
                    std::vector<uint32_t> shown = picture.Read();
                    if (!before.empty())
                    {
                        // Some styles are mostly dark, so the light that is there counts.
                        const double difference = Difference(before, shown) / Describe(shown).light;
                        const std::wstring result =
                            std::format(L"{}: {:.4f} of the light within a second", style.name, difference);
                        Microsoft::VisualStudio::CppUnitTestFramework::Logger::WriteMessage(result.c_str());
                        Assert::IsTrue(difference > 0.1, result.c_str());
                    }
                    before = std::move(shown);
                }
            }
            // The light goes out completely.
            renderer.SetLight(0);
            renderer.Show(picture.Target(), Size, rules->Step(follower.Rest(), 0.5f), 1,
                          1.0f / StepsPerSecond);
            Assert::IsTrue(Describe(picture.Read()).light < 0.005, style.name);
        }
    }

    // In parts, so that they can run at the same time.
    TEST_METHOD(PicturesMoveWithoutMusicFirst)
    {
        PicturesMoveWithoutMusic(Quarter(0));
    }
    TEST_METHOD(PicturesMoveWithoutMusicSecond)
    {
        PicturesMoveWithoutMusic(Quarter(1));
    }
    TEST_METHOD(PicturesMoveWithoutMusicThird)
    {
        PicturesMoveWithoutMusic(Quarter(2));
    }
    TEST_METHOD(PicturesMoveWithoutMusicFourth)
    {
        PicturesMoveWithoutMusic(Quarter(3));
    }
    TEST_METHOD(PicturesStayAliveForMinutesFirst)
    {
        PicturesStayAliveForMinutes(Quarter(0));
    }
    TEST_METHOD(PicturesStayAliveForMinutesSecond)
    {
        PicturesStayAliveForMinutes(Quarter(1));
    }
    TEST_METHOD(PicturesStayAliveForMinutesThird)
    {
        PicturesStayAliveForMinutes(Quarter(2));
    }
    TEST_METHOD(PicturesStayAliveForMinutesFourth)
    {
        PicturesStayAliveForMinutes(Quarter(3));
    }
    TEST_METHOD(SameInputLeadsToTheSamePictureFirst)
    {
        SameInputLeadsToTheSamePicture(Quarter(0));
    }
    TEST_METHOD(SameInputLeadsToTheSamePictureSecond)
    {
        SameInputLeadsToTheSamePicture(Quarter(1));
    }
    TEST_METHOD(SameInputLeadsToTheSamePictureThird)
    {
        SameInputLeadsToTheSamePicture(Quarter(2));
    }
    TEST_METHOD(SameInputLeadsToTheSamePictureFourth)
    {
        SameInputLeadsToTheSamePicture(Quarter(3));
    }
    TEST_METHOD(PicturesBetweenStepsFitInFirst)
    {
        PicturesBetweenStepsFitIn(Quarter(0));
    }
    TEST_METHOD(PicturesBetweenStepsFitInSecond)
    {
        PicturesBetweenStepsFitIn(Quarter(1));
    }
    TEST_METHOD(PicturesBetweenStepsFitInThird)
    {
        PicturesBetweenStepsFitIn(Quarter(2));
    }
    TEST_METHOD(PicturesBetweenStepsFitInFourth)
    {
        PicturesBetweenStepsFitIn(Quarter(3));
    }
    TEST_METHOD(MixedAndChangingStylesStayAliveFirst)
    {
        MixedAndChangingStylesStayAlive(Quarter(0));
    }
    TEST_METHOD(MixedAndChangingStylesStayAliveSecond)
    {
        MixedAndChangingStylesStayAlive(Quarter(1));
    }
    TEST_METHOD(MixedAndChangingStylesStayAliveThird)
    {
        MixedAndChangingStylesStayAlive(Quarter(2));
    }
    TEST_METHOD(MixedAndChangingStylesStayAliveFourth)
    {
        MixedAndChangingStylesStayAlive(Quarter(3));
    }
    TEST_METHOD(EachEffectChangesThePictureFirst)
    {
        EachEffectChangesThePicture(Quarter(0));
    }
    TEST_METHOD(EachEffectChangesThePictureSecond)
    {
        EachEffectChangesThePicture(Quarter(1));
    }
    TEST_METHOD(EachEffectChangesThePictureThird)
    {
        EachEffectChangesThePicture(Quarter(2));
    }
    TEST_METHOD(EachEffectChangesThePictureFourth)
    {
        EachEffectChangesThePicture(Quarter(3));
    }
    TEST_METHOD(StylesDoNotFlashFirst)
    {
        StylesDoNotFlash(Quarter(0));
    }
    TEST_METHOD(StylesDoNotFlashSecond)
    {
        StylesDoNotFlash(Quarter(1));
    }
    TEST_METHOD(StylesDoNotFlashThird)
    {
        StylesDoNotFlash(Quarter(2));
    }
    TEST_METHOD(StylesDoNotFlashFourth)
    {
        StylesDoNotFlash(Quarter(3));
    }

private:
    static std::span<const Style> Quarter(size_t index)
    {
        const std::span<const Style> styles = AllStyles();
        const size_t start = styles.size() * index / 4;
        return styles.subspan(start, styles.size() * (index + 1) / 4 - start);
    }
};

} // namespace mirrie::tests
