#include <Windows.h>
#include <CppUnitTest.h>

#include <cmath>
#include <format>
#include <fstream>

#include <wil/resource.h>

#include "Styles/Director.h"
#include "Styles/SavedVariations.h"
#include "Styles/SongColors.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

constexpr slipway::ProgramIdentity Test{L"MirrieVariationTest", L"xcruell/Mirrie"};

std::vector<uint8_t> Pixels(size_t count, uint8_t red, uint8_t green, uint8_t blue)
{
    std::vector<uint8_t> pixels;
    for (size_t index = 0; index < count; ++index)
    {
        pixels.insert(pixels.end(), {blue, green, red, 255});
    }
    return pixels;
}

} // namespace

TEST_CLASS(VariationTests)
{
public:
    TEST_METHOD_INITIALIZE(Start)
    {
        m_com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        // Tests can run side by side in several processes.
        m_folder = std::filesystem::temp_directory_path() / L"MirrieTest" /
                   std::format(L"Variations{}", GetCurrentProcessId());
        std::filesystem::remove_all(m_folder);
        std::filesystem::create_directories(m_folder);
    }
    TEST_METHOD_CLEANUP(End)
    {
        std::filesystem::remove_all(m_folder);
        m_com.reset();
    }

    TEST_METHOD(SavedVariationsComeBackExactly)
    {
        const VariationsFile file{m_folder / L"variations.json", Test};
        Assert::IsTrue(file.Load().Value().remembered.empty());
        SavedVariations variations;
        const Variation mixed{.style = StyleId::Melt,
                              .seed = 0xFEDCBA9876543211,
                              .trip = 0.7f,
                              .mixing = Mixing::Chosen,
                              .companion = StyleId::Growth};
        const Variation plain{.style = StyleId::Signal, .seed = 3, .mixing = Mixing::Never};
        SavedVariations::Put(variations.remembered, {NameOf(mixed), mixed});
        SavedVariations::Put(variations.ofSongs, {L"Größe \"1\"", mixed});
        SavedVariations::Put(variations.ofSongs, {L"Größe \"1\"", plain});
        Assert::IsFalse(file.Save(variations).has_value());
        const SavedVariations read = file.Load().Value();
        Assert::AreEqual(L"Melt + Growth 3211", read.remembered.at(0).name.c_str());
        const Variation& same = read.remembered[0].variation;
        Assert::IsTrue(same.seed == mixed.seed && same.style == mixed.style &&
                       CompanionOf(same) == StyleId::Growth);
        Assert::AreEqual(0.7f, same.trip, 0.0001f);
        // The later one has taken the place.
        Assert::AreEqual(size_t{1}, read.ofSongs.size());
        const Variation* const ofSong = SavedVariations::Find(read.ofSongs, L"Größe \"1\"");
        Assert::IsTrue(ofSong && ofSong->style == StyleId::Signal && !CompanionOf(*ofSong));
        Assert::IsNull(SavedVariations::Find(read.ofSongs, L"unknown"));
    }

    TEST_METHOD(StrangeFilesDoNotHurt)
    {
        const VariationsFile file{m_folder / L"variations.json", Test};
        std::ofstream{m_folder / L"variations.json"}
            << R"({"version":9,"remembered":[{"name":"a","style":"From the future","seed":"1"},)"
               R"({"name":"b","style":"Melt","seed":"xyz"},{"name":"c","style":"Melt","seed":"F","trip":70}]})";
        const SavedVariations read = file.Load().Value();
        Assert::AreEqual(size_t{1}, read.remembered.size());
        Assert::AreEqual(Variation::WildestTrip, read.remembered[0].variation.trip);
        std::ofstream{m_folder / L"variations.json"} << "no json";
        Assert::IsFalse(file.Load().HasValue());
    }

    TEST_METHOD(ShownVariationLeadsToTheSamePicture)
    {
        Director first{{.seed = 21}, {.pace = ChangePace::Often}};
        const MusicFeatures music{.bass = 0.5f, .intensity = 0.6f};
        const StyleId start = first.Style();
        while (first.Style() == start)
        {
            (void)first.Step(music);
        }
        // What the director has chosen by itself can be asked for as well.
        Director second{first.Shown(), {.changesStyle = false}};
        Assert::IsTrue(second.Style() == first.Style());
        Assert::IsTrue(second.Shown().seed == first.Shown().seed);
        Assert::IsTrue(CompanionOf(second.Shown()) == CompanionOf(first.Shown()));
        // The style of the user again, although nothing else has changed.
        first.Follow({.seed = 21});
        Assert::IsFalse(first.Style() == start);
        first.Follow({.seed = 21, .request = 1});
        Assert::IsTrue(first.Style() == start);
    }

    TEST_METHOD(CoversGiveTheirColors)
    {
        // Mostly gray, with some orange and a little blue.
        std::vector<uint8_t> cover = Pixels(800, 60, 60, 62);
        for (const std::vector<uint8_t>& more : {Pixels(150, 240, 120, 20), Pixels(50, 30, 60, 220)})
        {
            cover.insert(cover.end(), more.begin(), more.end());
        }
        const std::optional<SongColors> colors = ColorsOf(cover);
        Assert::IsTrue(colors.has_value());
        const Color& orange = (*colors)[1];
        const Color& blue = (*colors)[2];
        Assert::IsTrue(orange[0] > orange[1] && orange[1] > orange[2]);
        Assert::IsTrue(blue[2] > blue[0] && blue[2] > blue[1]);
        Assert::IsFalse(ColorsOf(Pixels(1000, 128, 128, 128)).has_value());
        Assert::IsFalse(ColorsOf({}).has_value());
        const SongColors around = ColorsAround(58, 155, 245);
        Assert::IsTrue(around[2][2] > around[2][0]);
    }

    TEST_METHOD(ChosenColorsArriveSoftly)
    {
        Director director{{.seed = 2}, {.changesStyle = false}};
        const MusicFeatures music{.bass = 0.5f};
        for (int step = 0; step < 60; ++step)
        {
            (void)director.Step(music);
        }
        const SongColors red{Color{0.1f, 0, 0, 1}, Color{1, 0, 0, 1}, Color{1, 0, 0, 1}, Color{1, 0, 0, 1},
                             Color{1, 0.9f, 0.9f, 1}};
        director.UseColors(red);
        StageValues before = director.Step(music);
        for (int step = 0; step < 5 * StepsPerSecond; ++step)
        {
            const StageValues values = director.Step(music);
            for (size_t part = 0; part < 3; ++part)
            {
                Assert::IsTrue(std::abs(values.palette[1][part] - before.palette[1][part]) < 0.03f);
            }
            before = values;
        }
        Assert::AreEqual(1.0f, before.palette[1][0], 0.02f);
        Assert::AreEqual(0.0f, before.palette[1][1], 0.02f);
    }

    TEST_METHOD(CoverAppearsAndLeavesAgain)
    {
        Director director{{.seed = 2}, {.changesStyle = false}};
        const auto shownSteps = [&](int seconds) {
            int steps = 0;
            for (int step = 0; step < seconds * StepsPerSecond; ++step)
            {
                steps += director.Step({.bass = 0.5f}).cover > 0 ? 1 : 0;
            }
            return steps;
        };
        Assert::AreEqual(0, shownSteps(30));
        director.ShowCover(true);
        const int once = shownSteps(30);
        Assert::IsTrue(once > 2 * StepsPerSecond && once < 4 * StepsPerSecond);
        director.ShowCover(false);
        Assert::AreEqual(0, shownSteps(120));
    }

private:
    wil::unique_couninitialize_call m_com{false};
    std::filesystem::path m_folder;
};

} // namespace mirrie::tests
