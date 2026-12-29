#pragma once

#include <deque>
#include <span>
#include <vector>

#include "PictureTexture.h"

namespace mirrie::tests
{

// Looks for flashes in finished pictures, after the definition of WCAG 2.3.1 and without any knowledge of
// FlashGuard: opposing changes of the relative luminance by 0.1 or more where the darker one is below 0.8, or
// of a saturated red, more than three times within a second, on more than a quarter of any area that covers
// ten degrees of the view. As W3C explains, the area counts what "is actually flashing at the same time", so
// a shape that lights up one place after the other is no large flash.
class FlashCheck
{
public:
    FlashCheck(PictureSize size, double picturesPerSecond);

    // Red, green, blue and one unused byte for each pixel, as they reach the screen.
    void Add(std::span<const uint32_t> picture);
    // The largest share of such an area that so far flashed at once, and too often within a second.
    [[nodiscard]] double WorstShare() const noexcept;

private:
    struct Turning
    {
        float lowest{1};
        float highest{};
        int direction{};
        std::deque<int> turns;

        void Follow(float value, float turn, float brightest, int number, double picturesPerSecond);
        // Whether there were more than three flashes in the last second, and the light just went that way (1
        // or -1).
        [[nodiscard]] bool Flashes(int way, int number, double picturesPerSecond) const;
    };

    static constexpr UINT BlockPixels = 4;
    // Seconds. Rather long, so that slow and uneven flashes count as one too.
    static constexpr double SameMoment = 0.1;

    // The largest share in any area of what is true for a block.
    [[nodiscard]] double LargestShare(const std::vector<int>& blocks) const;

    PictureSize m_size;
    PictureSize m_blocks;
    double m_picturesPerSecond;
    int m_number{};
    std::vector<Turning> m_light;
    std::vector<Turning> m_red;
    double m_worst{};
};

} // namespace mirrie::tests
