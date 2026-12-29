// FlashGuard, second step: the share of the area around each cell that rises at the same moment.
#include "Flash.hlsli"

Texture2D<float2> Rising : register(t0);
RWTexture2D<float2> Shares : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 sum = 0;
    for (int y = -AreaReach.y; y <= AreaReach.y; ++y)
    {
        for (int x = -AreaReach.x; x <= AreaReach.x; ++x)
        {
            // Nothing outside of the picture.
            sum += Rising[int2(id.xy) + int2(x, y)];
        }
    }
    Shares[id.xy] = sum / ((AreaReach.x * 2 + 1) * (AreaReach.y * 2 + 1));
}
