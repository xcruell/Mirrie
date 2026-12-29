// Source: a living reef, seen from close above. See GrowthRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"
#include "Relief.hlsli"
#include "Sharp.hlsli"

Texture2D<float4> Growing : register(t2);
Texture2D<float4> GrowingBefore : register(t3);
RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

float4 LifeAt(float2 uv)
{
    return lerp(ReadSharp(GrowingBefore, uv), ReadSharp(Growing, uv), StepShare);
}

float HeightAt(float2 uv)
{
    return LifeAt(uv).y;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    float2 size;
    Growing.GetDimensions(size.x, size.y);
    const float2 reach = 0.9 / size;
    const float4 life = LifeAt(uv);
    const float2 slope = float2(HeightAt(uv + float2(reach.x, 0)) - HeightAt(uv - float2(reach.x, 0)),
                                HeightAt(uv + float2(0, reach.y)) - HeightAt(uv - float2(0, reach.y)));
    const float3 normal = normalize(float3(-slope * Source[8].x, 1));
    const float height = saturate(life.y * 3);

    // Another colony far below, larger than it is, blurred by the water between.
    const float2 deepPlace = FromCenter(screen * 0.42 + normal.xy * 0.02 + 0.07 * Source[8].zw);
    const float deep = saturate(Growing.SampleLevel(Smooth, deepPlace, 0).y * 3);

    const float4 region = NoiseAt(float3(screen * 1.3 + Source[0].y, Source[0].x * 0.05));
    const float place = 0.3 * region.z + 0.45 * life.z + Source[0].z;
    const float tone = saturate(0.5 + 0.55 * region.w + 0.25 * life.z);
    const float sound = SoundAt(tone, length(screen) * 0.4);

    float3 color = PaletteAt(place + 0.55) * (0.02 + 0.07 * deep) + Palette[0].rgb * 0.25;
    const float light = saturate(dot(normal, normalize(float3(-0.55, -0.7, 0.55))));
    const float body = smoothstep(0.12, 0.55, height);
    const float3 skin = PaletteAt(place + 0.16 * height);
    // Light shines through where the flesh is thin.
    color = lerp(color, skin * (0.05 + 0.5 * light * light) * (0.45 + 0.9 * sound), body);
    const float rim = smoothstep(0.1, 0.32, height) * (1 - smoothstep(0.35, 0.75, height));
    color += lerp(PaletteAt(place + 0.33), Palette[4].rgb, 0.15) * rim * (0.05 + 1.35 * sound * sound + Source[8].y);
    // Rings as in a tree show how old each place is.
    const float rings = pow(0.5 + 0.5 * cos(life.z * 38 + region.x * 7 - Source[0].x * 0.6), 6);
    color += PaletteAt(place + 0.7) * rings * body * smoothstep(0.35, 0.75, Source[3].w) * (0.06 + 0.8 * sound * sound);
    // Whatever grows right now glows.
    color += lerp(PaletteAt(place + 0.5), Palette[4].rgb, 0.35) * saturate(life.w) * (0.5 + 1.2 * sound);
    color += Palette[4].rgb * Gloss(normal, float3(-0.6, -0.75, 0.75), 46) * body * (0.12 + 0.75 * Source[0].w);

    Fresh[id.xy] = float4(Sound(color), 1);
    const float2 way = Source[1].x * screen + Source[1].y * float2(screen.y, -screen.x) + Source[1].z * Current(screen * 1.6 + Source[0].y, Source[0].x * 0.05);
    Motion[id.xy] = way / float2(Aspect(), 1) * StepShare;
}
