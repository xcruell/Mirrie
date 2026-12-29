#include "FlashCheck.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mirrie::tests
{

namespace
{

float LinearOf(uint32_t value)
{
    static const std::array<float, 256> values = [] {
        std::array<float, 256> result{};
        for (size_t index = 0; index < result.size(); ++index)
        {
            const float share = static_cast<float>(index) / 255;
            result[index] = share <= 0.04045f ? share / 12.92f : std::pow((share + 0.055f) / 1.055f, 2.4f);
        }
        return result;
    }();
    return values[value & 0xFF];
}

} // namespace

FlashCheck::FlashCheck(PictureSize size, double picturesPerSecond)
    : m_size{size}, m_blocks{size.width / BlockPixels, size.height / BlockPixels},
      m_picturesPerSecond{picturesPerSecond}, m_light(m_blocks.width * m_blocks.height),
      m_red(m_blocks.width * m_blocks.height)
{
}

void FlashCheck::Turning::Follow(float value, float turn, float brightest, int number,
                                 double picturesPerSecond)
{
    lowest = std::min(lowest, value);
    highest = std::max(highest, value);
    const bool rises = direction <= 0 && value - lowest >= turn && lowest < brightest;
    const bool falls = direction >= 0 && highest - value >= turn && value < brightest;
    if (rises || falls)
    {
        direction = rises ? 1 : -1;
        turns.push_back(number);
        lowest = highest = value;
    }
    else if (direction > 0)
    {
        lowest = highest;
    }
    else if (direction < 0)
    {
        highest = lowest;
    }
    while (!turns.empty() && number - turns.front() >= picturesPerSecond)
    {
        turns.pop_front();
    }
}

bool FlashCheck::Turning::Flashes(int way, int number, double picturesPerSecond) const
{
    // Two opposing changes are one flash.
    if (turns.size() <= 6)
    {
        return false;
    }
    const int last = direction == way ? turns.back() : turns[turns.size() - 2];
    return number - last < SameMoment * picturesPerSecond;
}

void FlashCheck::Add(std::span<const uint32_t> picture)
{
    for (UINT row = 0; row < m_blocks.height; ++row)
    {
        for (UINT column = 0; column < m_blocks.width; ++column)
        {
            float light = 0;
            float red = 0;
            for (UINT y = row * BlockPixels; y < (row + 1) * BlockPixels; ++y)
            {
                for (UINT x = column * BlockPixels; x < (column + 1) * BlockPixels; ++x)
                {
                    const uint32_t pixel = picture[static_cast<size_t>(y) * m_size.width + x];
                    const float r = LinearOf(pixel);
                    const float g = LinearOf(pixel >> 8);
                    const float b = LinearOf(pixel >> 16);
                    light += 0.2126f * r + 0.7152f * g + 0.0722f * b;
                    red += r > 0 && r / (r + g + b) >= 0.8f ? std::max(r - g - b, 0.0f) * 320 : 0;
                }
            }
            constexpr float Pixels = BlockPixels * BlockPixels;
            const size_t index = static_cast<size_t>(row) * m_blocks.width + column;
            m_light[index].Follow(light / Pixels, 0.1f, 0.8f, m_number, m_picturesPerSecond);
            m_red[index].Follow(red / Pixels, 20, 1000, m_number, m_picturesPerSecond);
        }
    }
    std::vector<int> flashing(m_light.size());
    for (const int way : {1, -1})
    {
        for (size_t index = 0; index < flashing.size(); ++index)
        {
            const bool isFlashing = m_light[index].Flashes(way, m_number, m_picturesPerSecond) ||
                                    m_red[index].Flashes(way, m_number, m_picturesPerSecond);
            flashing[index] = isFlashing ? 1 : 0;
        }
        m_worst = std::max(m_worst, LargestShare(flashing));
    }
    ++m_number;
}

double FlashCheck::LargestShare(const std::vector<int>& blocks) const
{
    // Ten degrees are about a third of the width and height at the usual distance from the screen.
    const UINT width = m_blocks.width / 3;
    const UINT height = m_blocks.height / 3;
    int most = 0;
    for (UINT top = 0; top + height <= m_blocks.height; ++top)
    {
        for (UINT left = 0; left + width <= m_blocks.width; ++left)
        {
            int count = 0;
            for (UINT row = top; row < top + height; ++row)
            {
                const auto begin = blocks.begin() + static_cast<ptrdiff_t>(row) * m_blocks.width + left;
                count += static_cast<int>(std::count(begin, begin + width, 1));
            }
            most = std::max(most, count);
        }
    }
    return static_cast<double>(most) / (width * height);
}

double FlashCheck::WorstShare() const noexcept
{
    return m_worst;
}

} // namespace mirrie::tests
