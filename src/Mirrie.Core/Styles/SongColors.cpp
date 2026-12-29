#include "Styles/SongColors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "Styles/Palette.h"

namespace mirrie
{

namespace
{

constexpr float Turn = 2 * std::numbers::pi_v<float>;
constexpr size_t BytesPerPixel = 4;

struct Tone
{
    float lightness;
    float chroma;
    // In radians.
    float hue;
};

float ToLight(uint8_t value) noexcept
{
    const float share = static_cast<float>(value) / 255;
    return share <= 0.04045f ? share / 12.92f : std::pow((share + 0.055f) / 1.055f, 2.4f);
}

// The other way round than FromOklch.
Tone ToneOf(uint8_t red, uint8_t green, uint8_t blue) noexcept
{
    const float r = ToLight(red);
    const float g = ToLight(green);
    const float b = ToLight(blue);
    const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    const float a = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s;
    const float second = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
    return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s, std::hypot(a, second),
            std::atan2(second, a)};
}

float Distance(float first, float second) noexcept
{
    return std::abs(std::remainder(first - second, Turn));
}

SongColors Compose(const std::array<float, 3>& hues, float chroma) noexcept
{
    // Light and dark as the styles expect it, whatever the picture has.
    return {FromOklch(0.16f, std::min(chroma, 0.07f), hues[0]), FromOklch(0.45f, chroma, hues[0]),
            FromOklch(0.62f, chroma, hues[1]), FromOklch(0.76f, chroma, hues[2]),
            FromOklch(0.95f, std::min(chroma, 0.05f), hues[2])};
}

} // namespace

std::optional<SongColors> ColorsOf(std::span<const uint8_t> pixels)
{
    // Colorful pixels count more, because they are what one remembers.
    constexpr size_t Hues = 36;
    constexpr float LeastChroma = 0.035f;
    std::array<float, Hues> weights{};
    float chromaSum = 0;
    float weightSum = 0;
    const size_t count = pixels.size() / BytesPerPixel;
    for (size_t index = 0; index < count; ++index)
    {
        const uint8_t* const pixel = pixels.data() + index * BytesPerPixel;
        const Tone tone = ToneOf(pixel[2], pixel[1], pixel[0]);
        if (tone.chroma < LeastChroma || tone.lightness < 0.15f)
        {
            continue;
        }
        const float share = tone.hue / Turn + 1;
        weights[static_cast<size_t>(share * Hues) % Hues] += tone.chroma;
        chromaSum += tone.chroma * tone.chroma;
        weightSum += tone.chroma;
    }
    constexpr float ColorfulShare = 0.02f;
    if (count == 0 || weightSum / LeastChroma < static_cast<float>(count) * ColorfulShare)
    {
        return std::nullopt;
    }
    const auto weightAround = [&](size_t index) {
        return weights[(index + Hues - 1) % Hues] / 2 + weights[index] + weights[(index + 1) % Hues] / 2;
    };
    std::array<float, 3> hues{};
    float strongest = 0;
    for (size_t chosen = 0; chosen < hues.size(); ++chosen)
    {
        float best = 0;
        std::optional<float> found;
        for (size_t index = 0; index < Hues; ++index)
        {
            const float hue = (static_cast<float>(index) + 0.5f) / Hues * Turn;
            const bool isTaken = std::any_of(hues.begin(), hues.begin() + static_cast<ptrdiff_t>(chosen),
                                             [&](float taken) { return Distance(taken, hue) < Turn / 10; });
            if (const float weight = weightAround(index); !isTaken && weight > best)
            {
                best = weight;
                found = hue;
            }
        }
        strongest = std::max(strongest, best);
        // With one color only, its neighbors join in.
        constexpr float WorthShowing = 0.06f;
        hues[chosen] = found && best > strongest * WorthShowing
                           ? *found
                           : hues[0] + (chosen == 1 ? Turn / 9 : -Turn / 9);
    }
    return Compose(hues, std::clamp(chromaSum / weightSum * 1.25f, 0.09f, 0.24f));
}

SongColors ColorsAround(uint8_t red, uint8_t green, uint8_t blue) noexcept
{
    const Tone tone = ToneOf(red, green, blue);
    return Compose({tone.hue - Turn / 12, tone.hue, tone.hue + Turn / 8},
                   std::clamp(tone.chroma, 0.03f, 0.24f));
}

} // namespace mirrie
