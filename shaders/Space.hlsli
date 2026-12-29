#ifndef SPACE_HLSLI
#define SPACE_HLSLI

#include "Colors.hlsli"
#include "Noise.hlsli"

// Single stars in the direction, so small that they never look like disks.
float StarsAt(float3 direction, float fineness, float time)
{
    const float3 place = direction * fineness;
    const float3 cell = floor(place);
    const float3 chance = Hash(uint3((int3)cell + 4096));
    const float off = length(place - cell - 0.25 - 0.5 * chance);
    const float twinkle = 0.75 + 0.25 * sin(time * (1 + 4 * chance.y) + chance.x * 40);
    return pow(chance.z, 14) * exp(-off * off * 260) * twinkle;
}

// Stars, and clouds of gas in the colors of the palette. strength is how much of the gas glows.
float3 SpaceAt(float3 direction, float strength, float place, float time)
{
    const float4 wide = Clouds(direction * 1.7 + place, 4);
    const float4 fine = Clouds(direction * 3.6 + 1.3 * wide.xyz + place, 4);
    const float gas = pow(saturate(0.55 + 0.95 * wide.x + 0.4 * fine.y), 2.5);
    // Dark dust in front of it.
    const float dust = smoothstep(0.05, 0.3, abs(fine.x + 0.4 * wide.z));
    float3 color = Palette[0].rgb * 0.35;
    color += PaletteAt(place + 0.35 * wide.y + 0.25 * fine.z + 0.25) * gas * (0.25 + 0.75 * dust) * 0.55 * strength;
    const float stars = StarsAt(direction, 42, time) + 0.6 * StarsAt(direction, 90, time + 9);
    color += lerp(Palette[4].rgb, PaletteAt(place + wide.z), 0.3) * stars * 4;
    return color;
}

#endif
