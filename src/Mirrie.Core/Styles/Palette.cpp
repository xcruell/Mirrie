#include "Styles/Palette.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mirrie
{

namespace
{

constexpr float Turn = 2 * std::numbers::pi_v<float>;

} // namespace

Color FromOklch(float lightness, float chroma, float hue) noexcept
{
    // B. Ottosson, "A perceptual color space for image processing", 2020.
    Color color{0, 0, 0, 1};
    for (; chroma > 0.001f; chroma *= 0.95f)
    {
        const float a = chroma * std::cos(hue);
        const float b = chroma * std::sin(hue);
        const auto cube = [](float value) { return value * value * value; };
        const float l = cube(lightness + 0.3963377774f * a + 0.2158037573f * b);
        const float m = cube(lightness - 0.1055613458f * a - 0.0638541728f * b);
        const float s = cube(lightness - 0.0894841775f * a - 1.2914855480f * b);
        color = {4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
                 -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
                 -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s, 1};
        if (std::ranges::all_of(color, [](float value) { return value >= 0 && value <= 1; }))
        {
            return color;
        }
    }
    for (float& value : color)
    {
        value = std::clamp(value, 0.0f, 1.0f);
    }
    return color;
}

Palette::Palette(SeededRandom& random) noexcept
    : m_present{Choose(random, random.Between(0, Turn))}, m_target{m_present}
{
}

Palette::Scheme Palette::Choose(SeededRandom& random, float hue) noexcept
{
    // Neighbors, neighbors with an opposite, and three far apart, in degrees.
    constexpr std::array<std::array<float, 3>, 5> Distances{
        {{0, 45, 100}, {0, 40, 190}, {0, 150, 205}, {0, 110, 240}, {0, -60, 70}}};
    Scheme scheme{.hue = hue,
                  .distances = Distances[random.Whole(0, static_cast<int>(Distances.size()) - 1)],
                  .lightnesses = {random.Between(0.38f, 0.5f), random.Between(0.55f, 0.68f),
                                  random.Between(0.7f, 0.82f)},
                  .chroma = random.Between(0.17f, 0.25f)};
    for (float& distance : scheme.distances)
    {
        distance *= Turn / 360;
    }
    return scheme;
}

void Palette::Change(SeededRandom& random) noexcept
{
    // Never back to where it was.
    m_target = Choose(random, m_target.hue + random.Between(0.25f, 0.75f) * Turn);
}

std::array<Color, 5> Palette::Step(float warmth) noexcept
{
    constexpr float ChangeSeconds = 1.2f;
    constexpr float DriftSeconds = 420;
    constexpr float Share = 1 / (ChangeSeconds * StepsPerSecond);
    m_drift += Turn / (DriftSeconds * StepsPerSecond);
    const auto follow = [](float& value, float target) { value = std::lerp(value, target, Share); };
    follow(m_present.hue, m_target.hue);
    follow(m_present.chroma, m_target.chroma);
    for (size_t index = 0; index < m_present.distances.size(); ++index)
    {
        follow(m_present.distances[index], m_target.distances[index]);
        follow(m_present.lightnesses[index], m_target.lightnesses[index]);
    }
    const float hue = m_present.hue + m_drift + (warmth - 0.5f) * 0.7f;
    std::array<Color, 5> colors{};
    colors[0] = FromOklch(0.16f, 0.07f, hue + m_present.distances[0]);
    for (size_t index = 0; index < m_present.distances.size(); ++index)
    {
        colors[index + 1] =
            FromOklch(m_present.lightnesses[index], m_present.chroma, hue + m_present.distances[index]);
    }
    colors[4] = FromOklch(0.95f, 0.05f, hue + m_present.distances[2]);
    return colors;
}

} // namespace mirrie
