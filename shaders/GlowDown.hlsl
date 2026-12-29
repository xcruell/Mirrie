// Finish: makes the picture half as large, again and again. The small ones become the glow.
#include "Colors.hlsli"

Texture2D<float4> Large : register(t0);
RWTexture2D<float4> Small : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Small.GetDimensions(size.x, size.y);
    float2 largeSize;
    Large.GetDimensions(largeSize.x, largeSize.y);
    const float2 uv = (id.xy + 0.5) / size;
    const float2 pixel = 1 / largeSize;
    float4 sum = 0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            const float3 color = Large.SampleLevel(Smooth, uv + float2(x, y) * pixel * 1.5, 0).rgb;
            // A single bright pixel counts less, otherwise the glow would flicker.
            sum += float4(color, 1) * (2 - abs(x)) * (2 - abs(y)) / (1 + Luminance(color) * 0.25);
        }
    }
    Small[id.xy] = float4(Sound(sum.rgb / sum.a), 1);
}
