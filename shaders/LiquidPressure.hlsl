// Liquid, second part: finds the pressure that keeps it from being squeezed together. Runs several times.
#include "Liquid.hlsli"

Texture2D<float2> Velocity : register(t1);
Texture2D<float> PressureBefore : register(t2);
RWTexture2D<float> Pressure : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 texel;
    const float2 uv = PlaceOf(id.xy, Velocity, texel);
    const float2 aside = float2(texel.x, 0);
    const float2 down = float2(0, texel.y);
    const float spreading = (VelocityAt(Velocity, uv + aside).x - VelocityAt(Velocity, uv - aside).x + VelocityAt(Velocity, uv + down).y - VelocityAt(Velocity, uv - down).y) / 2;
    const float around = PressureBefore.SampleLevel(Smooth, uv + aside, 0) + PressureBefore.SampleLevel(Smooth, uv - aside, 0) + PressureBefore.SampleLevel(Smooth, uv + down, 0) + PressureBefore.SampleLevel(Smooth, uv - down, 0);
    Pressure[id.xy] = (around - spreading) / 4;
}
