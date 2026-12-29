#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "Styles/Director.h"
#include "Styles/Drift.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

// A steady piece at 120 beats a minute. Drops come where the test wants them.
MusicFeatures At(int step, double drop = -1)
{
    const double seconds = static_cast<double>(step) / StepsPerSecond;
    MusicFeatures music{.bass = 0.6f, .mid = 0.5f, .high = 0.4f, .loudness = 0.7f, .longLoudness = 0.7f};
    music.beat = seconds * 2;
    music.tempo = 120;
    music.beatConfidence = 1;
    music.intensity = 0.7f;
    music.course = Course::Climax;
    music.lowOnset = std::fmod(music.beat, 1.0) < 0.1 ? 1.0f : 0.0f;
    if (seconds < drop)
    {
        music.secondsToDrop = static_cast<float>(drop - seconds);
    }
    else if (drop >= 0)
    {
        music.drop = std::max(1 - static_cast<float>(seconds - drop) / 4, 0.0f);
    }
    return music;
}

// The step of each change, with the style that began there.
std::vector<std::pair<int, StyleId>> ChangesOf(Director& director, int seconds, double drop = -1)
{
    std::vector<std::pair<int, StyleId>> changes{{0, director.Style()}};
    for (int step = 0; step < seconds * StepsPerSecond; ++step)
    {
        (void)director.Step(At(step, drop));
        if (director.Style() != changes.back().second)
        {
            changes.emplace_back(step, director.Style());
        }
    }
    return changes;
}

} // namespace

TEST_CLASS(DirectorTests)
{
public:
    TEST_METHOD(SameVariationLeadsToTheSameShow)
    {
        Director first{{.seed = 5}};
        Director second{{.seed = 5}};
        Director other{{.seed = 6}};
        bool isDifferent = false;
        for (int step = 0; step < 200 * StepsPerSecond; ++step)
        {
            const StageValues values = first.Step(At(step));
            const StageValues same = second.Step(At(step));
            Assert::IsTrue(values.source == same.source && values.palette == same.palette);
            Assert::IsTrue(first.Style() == second.Style());
            isDifferent = isDifferent || other.Step(At(step)).palette != values.palette;
        }
        Assert::IsTrue(isDifferent);
    }

    TEST_METHOD(StaysWithTheStyleIfItMayNotChange)
    {
        for (const Style& style : AllStyles())
        {
            Director director{{.style = style.id, .seed = 3}, {.changesStyle = false}};
            Assert::AreEqual(size_t{1}, ChangesOf(director, 260).size(), style.name);
        }
    }

    TEST_METHOD(ChangesNowAndThenWithoutQuickRepetition)
    {
        Director director{{.seed = 9}, {.pace = ChangePace::Often}};
        const auto changes = ChangesOf(director, 900);
        Assert::IsTrue(changes.size() > 14 && changes.size() < 34);
        for (size_t index = 1; index < changes.size(); ++index)
        {
            Assert::IsTrue(changes[index].first - changes[index - 1].first > 25 * StepsPerSecond);
            Assert::IsTrue(index < 2 || changes[index].second != changes[index - 2].second);
        }
    }

    TEST_METHOD(GoesThroughTheListInOrder)
    {
        Director director{{.style = AllStyles()[0].id, .seed = 9},
                          {.pace = ChangePace::Often, .isShuffled = false}};
        // Long enough for the whole list.
        const auto changes = ChangesOf(director, 60 * static_cast<int>(AllStyles().size()));
        for (size_t index = 0; index < changes.size(); ++index)
        {
            Assert::IsTrue(changes[index].second == AllStyles()[index % AllStyles().size()].id);
        }
        Assert::IsTrue(changes.size() > AllStyles().size());
    }

    TEST_METHOD(WaitsForTheDropAndChangesThere)
    {
        // Without it, the change would come some seconds earlier.
        constexpr int Drop = 47;
        Director director{{.seed = 2}, {.pace = ChangePace::Often}};
        const auto changes = ChangesOf(director, 60, Drop);
        Assert::AreEqual(size_t{2}, changes.size());
        Assert::IsTrue(std::abs(changes[1].first - Drop * StepsPerSecond) <= 2);
    }

    TEST_METHOD(AnotherStyleTakesOverSoftly)
    {
        Director director{{.style = StyleId::Aurora, .seed = 1}, {.changesStyle = false}};
        Assert::AreEqual(0.0f, director.Step(At(0)).morph);
        director.Follow({.style = StyleId::Melt, .seed = 1});
        float before = 1;
        int steps = 0;
        for (; before > 0; ++steps)
        {
            const float morph = director.Step(At(steps)).morph;
            Assert::IsTrue(morph < before);
            before = morph;
        }
        Assert::IsTrue(steps > 2 * StepsPerSecond && steps < 5 * StepsPerSecond);
        // Only the trip changes nothing about the style.
        director.Follow({.style = StyleId::Melt, .seed = 1, .trip = 0.9f});
        Assert::AreEqual(0.0f, director.Step(At(steps)).morph);
    }

    TEST_METHOD(SeedDecidesAboutTheCompanion)
    {
        int mixed = 0;
        for (uint64_t seed = 0; seed < 300; ++seed)
        {
            const Variation variation{.style = StyleId::Melt, .seed = seed};
            const std::optional<StyleId> companion = CompanionOf(variation);
            Assert::IsTrue(companion == CompanionOf(variation));
            Assert::IsTrue(companion != StyleId::Melt);
            mixed += companion ? 1 : 0;
        }
        Assert::IsTrue(mixed > 40 && mixed < 200);
        Assert::IsFalse(CompanionOf({.seed = 1, .mixing = Mixing::Never}).has_value());
        Assert::IsTrue(
            CompanionOf({.style = StyleId::Aurora, .mixing = Mixing::Chosen, .companion = StyleId::Growth}) ==
            StyleId::Growth);
        // A style mixed with itself is only itself.
        Assert::IsFalse(
            CompanionOf({.style = StyleId::Growth, .mixing = Mixing::Chosen, .companion = StyleId::Growth})
                .has_value());
    }

    TEST_METHOD(DriftWandersFarWithoutJumps)
    {
        for (uint64_t seed = 0; seed < 20; ++seed)
        {
            SeededRandom random{seed};
            Drift drift{random};
            float before = drift.Step();
            float least = before;
            float most = before;
            for (int step = 0; step < 300 * StepsPerSecond; ++step)
            {
                const float value = drift.Step();
                Assert::IsTrue(std::abs(value - before) < 0.002f);
                least = std::min(least, value);
                most = std::max(most, value);
                before = value;
            }
            Assert::IsTrue(least >= 0 && most <= 1 && most - least > 0.35f);
        }
    }
};

} // namespace mirrie::tests
