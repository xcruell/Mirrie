#ifndef COLORS_HLSLI
#define COLORS_HLSLI

#include "Frame.hlsli"

// Relative luminance as WCAG defines it.
float Luminance(float3 color)
{
    return dot(color, float3(0.2126, 0.7152, 0.0722));
}

// Goes through the colors of the palette in a circle, once from 0 to 1.
float3 PaletteAt(float place)
{
    const float3 colors[4] = {Palette[0].rgb, Palette[1].rgb, Palette[2].rgb, Palette[3].rgb};
    const float position = frac(place) * 4;
    const uint index = min((uint)position, 3);
    const float share = smoothstep(0, 1, position - index);
    return lerp(colors[index], colors[(index + 1) % 4], share);
}

// Turns the color around gray by this angle, without changing how bright it is.
float3 TurnHue(float3 color, float angle)
{
    float sine;
    float cosine;
    sincos(angle, sine, cosine);
    const float3 axis = 0.57735;
    const float3 turned = color * cosine + cross(axis, color) * sine + axis * dot(axis, color) * (1 - cosine);
    const float before = Luminance(color);
    const float after = Luminance(max(turned, 0));
    return max(turned, 0) * (after > 1e-5 ? before / after : 1);
}

float3 ToScreen(float3 color)
{
    return color < 0.0031308 ? color * 12.92 : 1.055 * pow(max(color, 1e-6), 1 / 2.4) - 0.055;
}

#endif
