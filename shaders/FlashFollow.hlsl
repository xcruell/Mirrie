// FlashGuard, last step: measures what is really shown and counts the turns.
#include "Flash.hlsli"

Texture2D<float4> Shown : register(t0);
Texture2D<float2> Values : register(t1);
Texture2D<float2> Gains : register(t2);
Texture2D<float2> Holds : register(t3);
RWStructuredBuffer<FlashCell> Cells : register(u0);

Swing Follow(Swing swing, float value, float wanted, float turn, float turnsPerSecond)
{
    swing.wantsToRise = wanted > HighestOf(swing, turn) ? swing.wantsToRise + ShownSeconds : 0;
    swing.turns = min(swing.turns + turnsPerSecond * ShownSeconds, MostTurns);
    swing.sinceRise = min(swing.sinceRise + ShownSeconds, 1);
    if (swing.direction == 0)
    {
        // The very first picture.
        swing.direction = 1;
        swing.extreme = value;
        swing.turns = MostTurns;
        swing.sinceRise = 1;
    }
    else if ((value - swing.extreme) * swing.direction >= 0)
    {
        swing.extreme = value;
    }
    else if ((swing.extreme - value) * swing.direction > turn)
    {
        swing.sinceRise = swing.direction < 0 && swing.turns < 1 ? 0 : swing.sinceRise;
        swing.direction = -swing.direction;
        swing.extreme = value;
        swing.turns = max(swing.turns - 1, -1);
    }
    return swing;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= CellCount))
    {
        return;
    }
    const uint index = id.y * CellCount.x + id.x;
    const float2 present = Measure(Shown, id.xy);
    const float2 wanted = Values[id.xy];
    FlashCell cell = Cells[index];
    cell.light = Follow(cell.light, present.x, wanted.x, LightTurn, LightTurnsPerSecond);
    cell.red = Follow(cell.red, present.y, wanted.y, RedTurn, RedTurnsPerSecond);
    cell.light.taken = 1 - Gains[id.xy].x;
    cell.light.hold = Holds[id.xy].x;
    cell.red.taken = 1 - Gains[id.xy].y;
    cell.red.hold = Holds[id.xy].y;
    Cells[index] = cell;
}
