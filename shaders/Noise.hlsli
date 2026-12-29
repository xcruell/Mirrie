#ifndef NOISE_HLSLI
#define NOISE_HLSLI

#include "Frame.hlsli"

// Four independent soft noises from about -1 to 1, NoisePeriod cells wide, which repeat after that.
static const float NoisePeriod = 16;
Texture3D<float4> NoiseVolume : register(t0);

// "Hash Functions for GPU Rendering" by M. Jarzynski and M. Olano, 2020: pcg3d.
uint3 HashWhole(uint3 value)
{
    value = value * 1664525u + 1013904223u;
    value.x += value.y * value.z;
    value.y += value.z * value.x;
    value.z += value.x * value.y;
    value ^= value >> 16u;
    value.x += value.y * value.z;
    value.y += value.z * value.x;
    value.z += value.x * value.y;
    return value;
}

// From 0 to 1.
float3 Hash(uint3 value)
{
    return float3(HashWhole(value)) / 4294967295.0;
}

float4 NoiseAt(float3 place)
{
    return NoiseVolume.SampleLevel(Tiled, place / NoisePeriod, 0);
}

// Clouds: noise in several sizes. The turn between them hides the grid.
float4 Clouds(float3 place, int octaves)
{
    static const float3x3 Turned = {0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64};
    float4 sum = 0;
    float strength = 0.5;
    for (int octave = 0; octave < octaves; ++octave)
    {
        sum += NoiseAt(place) * strength;
        place = mul(Turned, place) * 2.03 + 7.7;
        strength *= 0.5;
    }
    return sum;
}

// Currents without sources: what flows with them neither piles up nor thins out.
float2 Current(float2 place, float time)
{
    const float reach = 0.06;
    const float right = NoiseAt(float3(place + float2(reach, 0), time)).x;
    const float left = NoiseAt(float3(place - float2(reach, 0), time)).x;
    const float below = NoiseAt(float3(place + float2(0, reach), time)).x;
    const float above = NoiseAt(float3(place - float2(0, reach), time)).x;
    return float2(below - above, left - right) / (2 * reach);
}

#endif
