// Finish: puts the small pictures together again, from the smallest to the largest. That is the glow.
#include "Frame.hlsli"

Texture2D<float4> Smaller : register(t0);
Texture2D<float4> Same : register(t1);
RWTexture2D<float4> Glowing : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Glowing.GetDimensions(size.x, size.y);
    float2 smallerSize;
    Smaller.GetDimensions(smallerSize.x, smallerSize.y);
    const float2 uv = (id.xy + 0.5) / size;
    const float2 pixel = 1 / smallerSize;
    float3 wide = 0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            wide += Smaller.SampleLevel(Smooth, uv + float2(x, y) * pixel, 0).rgb * (2 - abs(x)) * (2 - abs(y)) / 16;
        }
    }
    Glowing[id.xy] = float4(lerp(Same[id.xy].rgb, wide, GlowWidth), 1);
}
