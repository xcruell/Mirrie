// FlashGuard, fourth step: each cell takes over what its neighbors need. FlashApply can then pass softly from cell to
// cell, and every cell still gets enough.
#include "Flash.hlsli"

Texture2D<float2> Gains : register(t0);
RWTexture2D<float2> Spread : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 least = 1;
    for (int y = -4; y <= 4; ++y)
    {
        for (int x = -4; x <= 4; ++x)
        {
            const int2 cell = clamp(int2(id.xy) + int2(x, y), 0, int2(CellCount) - 1);
            least = min(least, lerp(Gains[cell], 1, smoothstep(1.4, 5, length(float2(x, y)))));
        }
    }
    Spread[id.xy] = least;
}
