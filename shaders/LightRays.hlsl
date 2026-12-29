// Finish: what bright light does in the air and in a lens: rays away from the center, and streaks to both sides.
#include "Colors.hlsli"

Texture2D<float4> Small : register(t0);
RWTexture2D<float4> Rays : register(u0);

// Only what is brighter than the rest.
float3 BrightAt(float2 uv)
{
    const float3 color = Small.SampleLevel(Smooth, uv, 0).rgb;
    const float light = Luminance(color);
    return color * light / (light + 1.2);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Rays.GetDimensions(size.x, size.y);
    const float2 uv = (id.xy + 0.5) / size;
    float3 light = 0;
    if (RayLight > 0)
    {
        static const int Readings = 32;
        const float2 way = (0.5 - uv) * 0.85 / Readings;
        float weight = 1;
        float weights = 0;
        for (int reading = 0; reading < Readings; ++reading)
        {
            light += BrightAt(uv + way * reading) * weight * RayLight;
            weights += weight;
            weight *= 0.955;
        }
        light /= weights;
    }
    if (StreakLight > 0)
    {
        static const int Reach = 20;
        float3 streak = 0;
        float weights = 0;
        for (int reading = -Reach; reading <= Reach; ++reading)
        {
            const float weight = exp(-abs(reading) * 0.16);
            streak += BrightAt(uv + float2(reading * 0.011 / Aspect(), 0)) * weight;
            weights += weight;
        }
        // Coated lenses give them a color of their own.
        light += streak / weights * StreakLight * lerp(1, Palette[2].rgb / max(Luminance(Palette[2].rgb), 0.05), 0.35);
    }
    Rays[id.xy] = float4(Sound(light), 1);
}
