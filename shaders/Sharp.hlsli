#ifndef SHARP_HLSLI
#define SHARP_HLSLI

#include "Frame.hlsli"

// Catmull-Rom in nine readings: stays sharp for much longer than the usual mixture of four pixels.
float4 ReadSharp(Texture2D<float4> picture, float2 uv)
{
    float2 size;
    picture.GetDimensions(size.x, size.y);
    const float2 place = uv * size;
    const float2 middle = floor(place - 0.5) + 0.5;
    const float2 f = place - middle;
    const float2 w0 = f * (-0.5 + f * (1 - 0.5 * f));
    const float2 w1 = 1 + f * f * (-2.5 + 1.5 * f);
    const float2 w2 = f * (0.5 + f * (2 - 1.5 * f));
    const float2 w3 = f * f * (-0.5 + 0.5 * f);
    const float2 w12 = w1 + w2;
    const float2 low = (middle - 1) / size;
    const float2 center = (middle + w2 / w12) / size;
    const float2 high = (middle + 2) / size;
    float4 color = picture.SampleLevel(Smooth, float2(low.x, low.y), 0) * w0.x * w0.y;
    color += picture.SampleLevel(Smooth, float2(center.x, low.y), 0) * w12.x * w0.y;
    color += picture.SampleLevel(Smooth, float2(high.x, low.y), 0) * w3.x * w0.y;
    color += picture.SampleLevel(Smooth, float2(low.x, center.y), 0) * w0.x * w12.y;
    color += picture.SampleLevel(Smooth, float2(center.x, center.y), 0) * w12.x * w12.y;
    color += picture.SampleLevel(Smooth, float2(high.x, center.y), 0) * w3.x * w12.y;
    color += picture.SampleLevel(Smooth, float2(low.x, high.y), 0) * w0.x * w3.y;
    color += picture.SampleLevel(Smooth, float2(center.x, high.y), 0) * w12.x * w3.y;
    color += picture.SampleLevel(Smooth, float2(high.x, high.y), 0) * w3.x * w3.y;
    return color;
}

#endif
