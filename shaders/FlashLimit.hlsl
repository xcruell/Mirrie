// FlashGuard, third step: how much of its light and red each cell keeps. Works like a limiter for sound. It is there at
// once when something rises too often, and lets go slowly.
#include "Flash.hlsli"

Texture2D<float2> Values : register(t0);
Texture2D<float2> Shares : register(t1);
StructuredBuffer<FlashCell> Cells : register(t2);
RWTexture2D<float2> Gains : register(u0);
RWTexture2D<float2> Holds : register(u1);

// Seconds until most of the light is back once it may rise again.
static const float Release = 0.06;

// The gain in x and the hold in y.
float2 Limit(Swing swing, float value, float turn, float share)
{
    const float highest = HighestOf(swing, turn);
    if (highest >= Unlimited)
    {
        return float2(1 - swing.taken * exp(-ShownSeconds / Release), 0);
    }
    // Only the light above the limit goes. What is darker stays as it is, or the picture would pump.
    const float limit = min(highest / max(value, 0.0001), 1);
    const float hold = limit < 1 ? max(swing.hold, smoothstep(HarmlessShare, LargeShare, share)) : 0;
    return float2(lerp(1, limit, hold), hold);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= CellCount))
    {
        return;
    }
    // The worst area that this cell belongs to.
    float2 share = 0;
    for (int y = -AreaReach.y; y <= AreaReach.y; ++y)
    {
        for (int x = -AreaReach.x; x <= AreaReach.x; ++x)
        {
            share = max(share, Shares[int2(id.xy) + int2(x, y)]);
        }
    }
    const float2 value = Values[id.xy];
    const FlashCell cell = Cells[id.y * CellCount.x + id.x];
    const float2 light = Limit(cell.light, value.x, LightTurn, share.x);
    const float2 red = Limit(cell.red, value.y, RedTurn, share.y);
    Gains[id.xy] = float2(light.x, red.x);
    Holds[id.xy] = float2(light.y, red.y);
}
