// FlashGuard, fifth step: makes the picture darker where it would flash. Everything in it stays sharp and in its place.
#include "Flash.hlsli"

Texture2D<float4> Wanted : register(t0);
Texture2D<float2> Spread : register(t1);
RWTexture2D<float4> Shown : register(u0);

// Takes a share of its saturated red away from a color. At most it turns to crimson with some magenta, which no
// longer counts as red but glows like it, and it stays as bright. All other colors stay as they are.
float3 WithLessRed(float3 color, float share)
{
    const float others = color.g + color.b;
    const float added = min(share * Weigh(color).y, max(color.r * 0.34 - others, 0));
    const float3 crimson = color + added * float3(0, 0.1, 0.9);
    return crimson * Luminance(color) / max(Luminance(crimson), 0.0001);
}

// Bright light that is only made darker looks gray. More color in it makes up for that, at the same luminance.
float3 Darker(float3 color, float share)
{
    static const float MoreColor = 1;
    const float light = Luminance(color);
    const float3 rich = max(lerp(light, color, 1 + (1 - share) * MoreColor), 0);
    return rich * light / max(Luminance(rich), 0.0001) * share;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 kept = SoftlyAt(Spread, (id.xy + 0.5) / ShownSize);
    const float3 color = Wanted[id.xy].rgb;
    Shown[id.xy] = float4(IsGuarded ? WithLessRed(Darker(color, kept.x), 1 - kept.y) : color, 1);
}
