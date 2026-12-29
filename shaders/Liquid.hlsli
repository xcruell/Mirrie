#ifndef LIQUID_HLSLI
#define LIQUID_HLSLI

#include "Frame.hlsli"

// The film is larger than what one sees of it, so that its edges stay outside. Everything here counts in the film.
static const float Shown = 0.8;

float2 ToFilm(float2 uv)
{
    return 0.5 + (uv - 0.5) * Shown;
}

// Velocities are in parts of the picture height for each step.

float2 PlaceOf(uint2 pixel, Texture2D<float2> field, out float2 texel)
{
    float2 size;
    field.GetDimensions(size.x, size.y);
    texel = 1 / size;
    return (pixel + 0.5) * texel;
}

float2 VelocityAt(Texture2D<float2> field, float2 uv)
{
    return field.SampleLevel(Smooth, uv, 0);
}

#endif
