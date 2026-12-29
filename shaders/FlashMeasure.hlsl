// FlashGuard, first step: how bright and how red each cell wants to be, and which ones are about to flash too often.
#include "Flash.hlsli"

Texture2D<float4> Wanted : register(t0);
StructuredBuffer<FlashCell> Cells : register(t1);
RWTexture2D<float2> Values : register(u0);
RWTexture2D<float2> Rising : register(u1);

float IsRising(Swing swing, float value, float turn)
{
    // What is held back for longer does not flash any more, so it must not count against its neighbors.
    const bool startsNow = value > HighestOf(swing, turn) && swing.wantsToRise < SameMoment;
    return startsNow || swing.sinceRise < SameMoment ? 1 : 0;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= CellCount))
    {
        return;
    }
    const float2 value = Measure(Wanted, id.xy);
    const FlashCell cell = Cells[id.y * CellCount.x + id.x];
    Values[id.xy] = value;
    Rising[id.xy] = float2(IsRising(cell.light, value.x, LightTurn), IsRising(cell.red, value.y, RedTurn));
}
