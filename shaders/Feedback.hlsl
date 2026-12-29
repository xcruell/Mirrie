// Warp and feedback: each picture is the last one, moved and bent, with a little of the source in it.
#include "Colors.hlsli"
#include "Noise.hlsli"
#include "Sharp.hlsli"

Texture2D<float4> Fresh : register(t1);
Texture2D<float2> Motion : register(t2);
Texture2D<float4> Tears : register(t3);
Texture2D<float4> Before : register(t4);
Texture2D<float4> CoverPicture : register(t5);
RWTexture2D<float4> Picture : register(u0);
// The whole movement, so that pictures between two steps can be shown.
RWTexture2D<float2> Moved : register(u1);

// The cover of the song in the middle, with how much of it shows. Its edge is as uneven as torn paper.
float4 CoverAt(float2 screen)
{
    static const float HalfHeight = 0.31;
    float2 size;
    CoverPicture.GetDimensions(size.x, size.y);
    const float2 place = (screen + 0.006 * Current(screen * 3, Time * 0.4)) / lerp(0.75, 1, Cover);
    const float2 half = HalfHeight * size / max(size.x, size.y);
    const float edge = length(max(abs(place) - half + 0.09, 0)) - 0.09 + 0.03 * Clouds(float3(screen * 5, Time * 0.3), 3).x;
    const float2 uv = place / half * 0.5 + 0.5;
    return float4(CoverPicture.SampleLevel(Smooth, saturate(uv), 0).rgb, Cover * smoothstep(0.012, -0.012, edge));
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    const float fromCenter = length(screen);

    // The warp of the whole picture, on top of what the source does.
    const float turn = Turn + Swirl * exp(-fromCenter * fromCenter * 9);
    float2 warp = Zoom * screen + turn * float2(screen.y, -screen.x);
    warp += Flow * Current(screen * FlowScale, Time * 0.13);
    // What an old style has left melts away while it still moves.
    float leftOver = 0;
    if (Morph > 0)
    {
        const float patches = 0.5 + 0.9 * Clouds(float3(screen * 1.7, Time * 0.1), 3).x;
        leftOver = smoothstep(0, 0.3, Morph * 1.5 - patches);
        warp += leftOver * 0.0035 * Current(screen * 2.6, Time * 0.2 + 30);
    }
    float2 moved = Motion[id.xy] + StepShare * warp / float2(Aspect(), 1);

    const float4 tear = Tears.SampleLevel(Smooth, uv, 0);
    const float hanging = tear.z;
    moved = lerp(moved, tear.xy * StepShare, hanging);
    float3 fresh = Fresh[id.xy].rgb;
    float covered = 0;
    if (Cover > 0)
    {
        const float4 cover = CoverAt(screen);
        fresh = lerp(fresh, cover.rgb, cover.a);
        covered = cover.a;
        moved *= 1 - 0.9 * covered;
    }
    const float2 origin = uv - moved;

    const float2 pixel = 1 / Size;
    const float3 left = Before.SampleLevel(Smooth, origin - float2(pixel.x, 0), 0).rgb;
    const float3 right = Before.SampleLevel(Smooth, origin + float2(pixel.x, 0), 0).rgb;
    const float3 above = Before.SampleLevel(Smooth, origin - float2(0, pixel.y), 0).rgb;
    const float3 below = Before.SampleLevel(Smooth, origin + float2(0, pixel.y), 0).rgb;
    const float3 sharp = ReadSharp(Before, origin).rgb;
    // What hangs for long would become furrowed.
    float3 old = sharp + StepShare * Detail * (1 - 0.8 * hanging) * (sharp - (left + right + above + below) / 4);
    // Sharpening must not build up from picture to picture.
    const float3 middle = Before.SampleLevel(Smooth, origin, 0).rgb;
    const float3 least = min(middle, min(min(left, right), min(above, below)));
    const float3 most = max(middle, max(max(left, right), max(above, below)));
    old = clamp(old, least, most);
    const float trail = max(Trail, max(leftOver, covered));
    if (trail < 1)
    {
        // What was hidden until now, or has left, does not look like anything the source shows around here.
        float3 darkest = fresh;
        float3 brightest = darkest;
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                const float3 near = Fresh.SampleLevel(Smooth, uv + float2(x, y) * 1.5 * pixel, 0).rgb;
                darkest = min(darkest, near);
                brightest = max(brightest, near);
            }
        }
        old = lerp(clamp(old, darkest, brightest), old, trail);
    }
    old = TurnHue(old, HueTurn * StepShare);

    // Where the old picture ends, there is only the new one. Where that one shows nothing, the edge is drawn out.
    const float2 outside = max(-origin, origin - 1) * Size;
    // What rushes past would only become streaks: it was small before and is large now.
    const float speed = length(moved * float2(Aspect(), 1)) / max(StepShare, 0.01);
    float share = lerp(1 - Keep, 0.85, smoothstep(0.004, 0.05, speed));
    share = lerp(share, 0.012, hanging);
    // Sources may leave places to the old picture.
    share *= (1 - leftOver) * Fresh[id.xy].a;
    share = max(share, 0.3 * covered);
    // On the way to the step, only a part of that has happened.
    share = 1 - pow(saturate(1 - share), StepShare);
    share = max(share, saturate(max(outside.x, outside.y)) * lerp(0.04, 1, Fresh[id.xy].a));
    Picture[id.xy] = float4(Sound(lerp(old, fresh, share)), 1);
    Moved[id.xy] = moved;
}
