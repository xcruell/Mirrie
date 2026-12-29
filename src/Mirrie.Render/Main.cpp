// The tool behind render.ps1: draws a song without a window and puts an overview into one picture.
#include <chrono>
#include <iostream>
#include <map>
#include <span>
#include <string>

#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "OffscreenPicture.h"
#include "ImageSet.h"
#include "Overview.h"
#include "Analysis/LiveFeatures.h"
#include "Slipway.Core/Platform/ImageFile.h"
#include "SongMeasurement.h"
#include "Styles/Director.h"
#include "VideoWriter.h"
#include "VisualRenderer.h"

namespace
{

using namespace mirrie;

struct Order
{
    std::filesystem::path song;
    std::filesystem::path output;
    Variation variation;
    bool changesStyle{};
    PictureSize size{1280, 720};
    // The size of each picture in the overview.
    UINT columns{4};
    double start{};
    double seconds{600};
    // An image that takes the place of the one in the song.
    std::wstring cover;
    // A folder with images for the styles that take some apart.
    std::filesystem::path images;
    // Everything between start and end, with its sound. None if empty.
    std::filesystem::path video;
    bool isLive{};
    bool isGuarded{};
};

[[noreturn]] void Refuse(const std::string& reason)
{
    throw std::invalid_argument{reason};
}

Order ReadOrder(std::span<wchar_t*> arguments)
{
    std::map<std::wstring, std::wstring> values;
    for (size_t index = 1; index + 1 < arguments.size(); index += 2)
    {
        values[arguments[index]] = arguments[index + 1];
    }
    const auto value = [&](const wchar_t* name, const std::wstring& usual) {
        const auto found = values.find(name);
        return found == values.end() ? usual : found->second;
    };
    Order order{.song = value(L"-song", L""), .output = value(L"-output", L"")};
    const std::optional<StyleId> style = FindStyle(value(L"-style", L"Wormhole"));
    if (order.song.empty() || order.output.empty() || !style)
    {
        Refuse("Needs -song, -output and the name of a -style.");
    }
    order.variation = {*style, std::stoull(value(L"-seed", L"1")), std::stof(value(L"-trip", L"0.5"))};
    order.variation.mixing = Mixing::Never;
    if (const std::wstring companion = value(L"-companion", L""); !companion.empty())
    {
        const std::optional<StyleId> found = FindStyle(companion);
        if (!found)
        {
            Refuse("There is no such -companion.");
        }
        order.variation.mixing = Mixing::Chosen;
        order.variation.companion = *found;
    }
    order.cover = value(L"-cover", L"");
    order.images = value(L"-images", L"");
    order.video = value(L"-video", L"");
    order.changesStyle = value(L"-changes", L"0") == L"1";
    order.size.height = static_cast<UINT>(std::stoul(value(L"-height", L"720")));
    order.size.width = order.size.height * 16 / 9;
    order.columns = static_cast<UINT>(std::stoul(value(L"-columns", L"4")));
    order.start = std::stod(value(L"-start", L"0"));
    order.seconds = std::stod(value(L"-seconds", L"600"));
    order.isGuarded = value(L"-guarded", L"0") == L"1";
    order.isLive = value(L"-live", L"0") == L"1";
    return order;
}

void Draw(const Order& order)
{
    const auto frames = MeasureSong(order.song);
    if (!frames.HasValue())
    {
        Refuse("The song cannot be read (error " + std::to_string(frames.Error().code) + ").");
    }
    const SongAnalysis song{frames.Value()};
    const double length = static_cast<double>(frames.Value().size()) / FeaturesPerSecond;
    const double end = std::min(order.start + order.seconds, length);

    // Two rows from all over the song, and one of pictures that follow directly.
    constexpr UINT SpreadRows = 2;
    constexpr int StepsBetween = 5;
    const UINT columns = order.columns;
    std::map<int, std::pair<UINT, UINT>> places;
    std::vector<double> marks;
    const int lastStep = static_cast<int>(end * StepsPerSecond) - 1;
    const int firstStep = static_cast<int>(order.start * StepsPerSecond);
    for (UINT index = 0; index < columns * SpreadRows; ++index)
    {
        const int step =
            firstStep + static_cast<int>((lastStep - firstStep) * (index + 1.0) / (columns * SpreadRows));
        places[step] = {index % columns, index / columns};
        marks.push_back(static_cast<double>(step) / StepsPerSecond);
    }
    const double moment = song.Drops().empty() ? (order.start + end) / 2 : song.Drops()[0];
    for (UINT index = 0; index < columns; ++index)
    {
        places[std::min(static_cast<int>(moment * StepsPerSecond) + 6 +
                            static_cast<int>(index) * StepsBetween,
                        lastStep - static_cast<int>(columns - index))] = {index, SpreadRows};
    }

    const GraphicsDevice graphics = GraphicsDevice::Create();
    VisualRenderer renderer{graphics};
    const OffscreenPicture picture{graphics, order.size};
    renderer.SetSize(order.size);
    renderer.SetGuarded(order.isGuarded);
    Director director{order.variation, {.changesStyle = order.changesStyle, .pace = ChangePace::Often}};
    if (!order.cover.empty())
    {
        constexpr int CoverSize = 512;
        const auto file = slipway::ImageFile::Open(order.cover);
        const auto cover = file ? file->Scale(CoverSize) : std::nullopt;
        if (!cover)
        {
            Refuse("The -cover cannot be read.");
        }
        renderer.SetCover({static_cast<UINT>(cover->size.width), static_cast<UINT>(cover->size.height)},
                          cover->pixels);
        director.UseColors(ColorsOf(cover->pixels));
        director.ShowCover(true);
    }
    if (!order.images.empty())
    {
        const auto images = LoadImages(order.images, order.variation.seed);
        if (!images.HasValue() || images.Value().pixels.empty())
        {
            Refuse("There are no -images that can be read.");
        }
        renderer.SetImages(images.Value().size, images.Value().pixels);
    }
    VideoFrames filmed{graphics, order.size};
    std::optional<VideoWriter> video;
    if (!order.video.empty())
    {
        video.emplace(order.video, order.size);
        video->Add({.song = order.song, .songSeconds = static_cast<double>(firstStep) / StepsPerSecond});
    }
    LiveFeatures live;
    std::vector<MusicFeatures> heard;
    for (const SoundFrame& frame : frames.Value())
    {
        heard.push_back(live.Next(frame));
    }
    Overview overview{order.size, columns, SpreadRows + 1};
    const auto begin = std::chrono::steady_clock::now();
    // From the start, because a picture depends on everything before it.
    for (int step = 0; step <= lastStep; ++step)
    {
        const double time = static_cast<double>(step) / StepsPerSecond;
        const MusicFeatures music =
            order.isLive ? heard[std::min(static_cast<size_t>(time * FeaturesPerSecond), heard.size() - 1)]
                         : song.At(time);
        const StageValues values = director.Step(music);
        renderer.Step(director.Style(), values, music);
        renderer.Show(picture.Target(), picture.Size(), values, 1, 1.0f / StepsPerSecond);
        if (video && step >= firstStep)
        {
            renderer.Film(filmed, step - firstStep);
            while (std::optional<VideoFrame> frame = filmed.Take(false))
            {
                video->Add(std::move(*frame), false);
            }
        }
        if (const auto place = places.find(step); place != places.end())
        {
            overview.Place(place->second.first, place->second.second, picture.Read());
        }
        else if (step % 8 == 0)
        {
            // Otherwise the work piles up in front of the graphics card.
            graphics.context->Flush();
        }
    }
    if (video)
    {
        while (std::optional<VideoFrame> frame = filmed.Take(true))
        {
            video->Add(std::move(*frame), false);
        }
        video->Finish(static_cast<double>(lastStep + 1 - firstStep) / StepsPerSecond);
    }
    (void)picture.Read();
    const double needed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    overview.DrawMusic(song, length, marks);
    overview.Save(order.output);
    std::wcout << order.output.wstring() << L"\n"
               << needed * 1000 / (lastStep + 1) << L" ms per picture, tempo " << song.At(length / 2).tempo
               << L", confidence " << song.At(length / 2).beatConfidence << L", drops " << song.Drops().size()
               << L"\n";
}

} // namespace

int wmain(int count, wchar_t* arguments[])
{
    try
    {
        const auto apartment = wil::CoInitializeEx(COINIT_MULTITHREADED);
        Draw(ReadOrder({arguments, static_cast<size_t>(count)}));
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
