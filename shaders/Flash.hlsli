// Shared by the steps of FlashGuard. Its cells are so small that the light within one is almost even.
#ifndef FLASH_HLSLI
#define FLASH_HLSLI

#include "Colors.hlsli"

// How one value of a cell went up and down, as it was shown.
struct Swing
{
    // The highest or lowest value since it last turned, and whether it was going up (1) or down (-1).
    float extreme;
    float direction;
    // How many turns are allowed right now.
    float turns;
    // Seconds since it rose although no turn was left.
    float sinceRise;
    // Seconds since it wants to rise too often, or 0.
    float wantsToRise;
    // How strongly it is held back while it does, from 0 to 1.
    float hold;
    // The share that was taken away in the last picture.
    float taken;
};

struct FlashCell
{
    Swing light;
    Swing red;
};

static const uint2 CellCount = uint2(48, 32);

// WCAG counts a turn of the relative luminance by 0.1. A little less, because the cells are only samples.
static const float LightTurn = 0.09;
// The change of (R - G - B) * 320 by more than 20, in the older and stricter definition of a red flash.
static const float RedTurn = 0.05;
// Three flashes a second are six turns. With what is saved up and what comes back, there are never more.
static const float MostTurns = 2;
static const float LightTurnsPerSecond = 3.5;
static const float RedTurnsPerSecond = 2;
// What rises within this time seems to flash at once.
static const float SameMoment = 0.05;
// WCAG 2.3.1 allows flashes on up to a quarter of ten degrees of the view, about a third of the width and height of a
// picture. Below the first share of such an area nothing happens, and from the second one on the limit holds.
static const int2 AreaReach = int2(8, 5);
static const float HarmlessShare = 0.15;
static const float LargeShare = 0.2;

// The values of the cells at a place, so soft that their borders do not show: a cubic B-spline in four readings.
float2 SoftlyAt(Texture2D<float2> cells, float2 uv)
{
    const float2 place = uv * CellCount - 0.5;
    const float2 f = frac(place);
    const float2 middle = place - f + 0.5;
    const float2 w0 = (1 - f) * (1 - f) * (1 - f) / 6;
    const float2 w1 = (4 - 6 * f * f + 3 * f * f * f) / 6;
    const float2 w3 = f * f * f / 6;
    const float2 low = w0 + w1;
    const float2 high = 1 - low;
    const float2 before = (middle - 1 + w1 / low) / CellCount;
    const float2 after = (middle + 1 + w3 / high) / CellCount;
    return low.y * (low.x * cells.SampleLevel(Smooth, before, 0) +
                    high.x * cells.SampleLevel(Smooth, float2(after.x, before.y), 0)) +
           high.y * (low.x * cells.SampleLevel(Smooth, float2(before.x, after.y), 0) +
                     high.x * cells.SampleLevel(Smooth, after, 0));
}

// The light in x, and in y how much saturated red there is.
float2 Weigh(float3 color)
{
    const float isRed = color.r >= 0.75 * (color.r + color.g + color.b) ? 1 : 0;
    return float2(Luminance(color), isRed * max(color.r - color.g - color.b, 0));
}

// The average of a cell.
float2 Measure(Texture2D<float4> picture, uint2 cell)
{
    static const uint Readings = 8;
    float2 sum = 0;
    for (uint y = 0; y < Readings; ++y)
    {
        for (uint x = 0; x < Readings; ++x)
        {
            const float2 uv = (cell + (float2(x, y) + 0.5) / Readings) / CellCount;
            sum += Weigh(picture.SampleLevel(Smooth, uv, 0).rgb);
        }
    }
    return sum / (Readings * Readings);
}

// More than any light.
static const float Unlimited = 100;

// How far a value may rise while it has no turn left.
float HighestOf(Swing swing, float turn)
{
    return swing.direction < 0 && swing.turns < 1 ? max(swing.extreme, 0) + turn * 0.85 : Unlimited;
}

#endif
