// Liquid, third part: the pressure pushes it away, and it flows around itself.
#include "Liquid.hlsli"

Texture2D<float2> VelocityBefore : register(t1);
Texture2D<float> Pressure : register(t2);
RWTexture2D<float2> Velocity : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 texel;
    const float2 uv = PlaceOf(id.xy, VelocityBefore, texel);
    const float2 slope = float2(Pressure.SampleLevel(Smooth, uv + float2(texel.x, 0), 0) - Pressure.SampleLevel(Smooth, uv - float2(texel.x, 0), 0),
                                Pressure.SampleLevel(Smooth, uv + float2(0, texel.y), 0) - Pressure.SampleLevel(Smooth, uv - float2(0, texel.y), 0)) / 2;
    Velocity[id.xy] = VelocityAt(VelocityBefore, uv) - slope;
}
