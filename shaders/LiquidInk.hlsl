// Liquid, fourth part: what swims in it. x is how thick the film is, yzw are its colors.
#include "Liquid.hlsli"
#include "Noise.hlsli"
#include "Sharp.hlsli"

Texture2D<float2> Velocity : register(t1);
Texture2D<float4> InkBefore : register(t2);
// What the style before has left behind, only for the very first step.
Texture2D<float4> LeftOver : register(t3);
RWTexture2D<float4> Ink : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Ink.GetDimensions(size.x, size.y);
    const float2 uv = (id.xy + 0.5) / size;
    const float2 screen = ToCenter(uv);
    const float2 aspect = float2(Aspect(), 1);

    // Fresh ink rises everywhere, in large clouds that slowly change.
    const float3 place = float3(screen * 1.5 + Source[0].y, Source[0].x * 0.05);
    const float4 clouds = Clouds(place + 0.8 * float3(NoiseAt(place * 0.7).xy, 0), 3);
    const float4 fresh = 0.5 + clouds * 1.1;
    const float4 old = LeftOver.SampleLevel(Smooth, uv, 0);
    if (old.a > 0)
    {
        const float3 seen = old.rgb / (old.rgb + 0.3);
        Ink[id.xy] = float4(dot(seen, 0.4), seen);
        return;
    }
    // Follows the way back in two halves, which turns with the eddies.
    const float2 half = uv - VelocityAt(Velocity, uv) / aspect * 0.5;
    const float2 origin = uv - VelocityAt(Velocity, half) / aspect;
    float4 ink = InkBefore.SampleLevel(Smooth, origin, 0);
    const float4 sharp = ReadSharp(InkBefore, origin);
    ink = lerp(ink, sharp, 0.6);
    ink = lerp(ink, fresh, Source[1].z);
    // Drops fall where it is stirred with force, and push the film aside.
    for (int stirrer = 0; stirrer < 4; ++stirrer)
    {
        const float2 off = screen - Source[3 + stirrer].xy;
        const float reach = Source[8][stirrer] * 0.8;
        const float near = exp(-dot(off, off) / (reach * reach) * 1.5) * Source[9][stirrer];
        const float4 drop = float4(1.1, frac(stirrer * 0.31 + Source[0].x * 0.03), 1 - 0.3 * stirrer, 0.5);
        ink = lerp(ink, drop, saturate(near));
    }
    Ink[id.xy] = clamp(ink, -0.5, 2);
}
