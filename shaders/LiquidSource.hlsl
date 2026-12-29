// Source: a thin film of oil and liquid glass, lit from above. See MeltRules for the values.
#include "Colors.hlsli"
#include "Liquid.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"
#include "Relief.hlsli"
#include "Sharp.hlsli"

Texture2D<float2> Velocity : register(t2);
Texture2D<float4> Ink : register(t3);
RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 aspect = float2(Aspect(), 1);
    const float2 shown = (id.xy + 0.5) / Size;
    const float2 velocity = VelocityAt(Velocity, ToFilm(shown)) / aspect;
    // On the way to a step, the film has not arrived yet.
    const float2 uv = ToFilm(shown) + velocity * (1 - StepShare);
    float2 size;
    Ink.GetDimensions(size.x, size.y);
    const float2 reach = 2.2 / size;
    const float4 ink = ReadSharp(Ink, uv);
    const float4 left = ReadSharp(Ink, uv - float2(reach.x, 0));
    const float4 right = ReadSharp(Ink, uv + float2(reach.x, 0));
    const float4 above = ReadSharp(Ink, uv - float2(0, reach.y));
    const float4 below = ReadSharp(Ink, uv + float2(0, reach.y));
    // The height mixes all of them, so that every border shows as a fold.
    const float4 heights = float4(0.55, 0.3, 0.18, 0.1);
    const float2 slope = float2(dot(right - left, heights), dot(below - above, heights)) * size.y / 4.4;
    const float3 normal = normalize(float3(-slope * 0.11, 1));
    const float hollow = dot(left + right + above + below - 4 * ink, heights);

    // Light bends in the film and shows the depth below it at another place.
    const float2 screen = ToCenter(uv);
    const float2 bent = screen + normal.xy * Source[2].y;
    const float4 deep = Clouds(float3(bent * 1.1 + Source[0].y + 20, Source[0].x * 0.04), 3);
    float3 color = PaletteAt(ink.z * 0.35 + deep.x * 0.5 + 0.1) * (0.03 + 0.2 * saturate(0.5 + deep.y * 1.4));

    // Bands of color as on oil: they follow how thick the film is and from where one looks.
    const float4 wide = Clouds(float3(screen * 0.9 + 0.35 * ink.xy + Source[0].y + 40, Source[0].x * 0.05), 2);
    const float bands = ink.x * Source[2].x + ink.y * 0.8 + (1 - normal.z) * 1.7 + wide.x * (1 + Source[2].x);
    const float sound = SoundAt(saturate(ink.w * 0.9), length(screen) * 0.25);
    const float film = saturate(1.15 - abs(ink.x - 0.55) * 1.1);
    const float3 shimmer = PaletteAt(bands + Source[0].x * 0.015);
    const float wave = 0.5 + 0.5 * cos(6.28318 * (bands * 1.7 + 0.2));
    color += shimmer * film * (0.09 + 0.4 * wave * wave) * (0.45 + Source[2].w * sound);
    // Folds catch light on one side and are dark on the other.
    color *= 0.55 + 0.9 * saturate(dot(normal, normalize(float3(-0.5, -0.7, 0.75))));
    // Where the film is thin, light gathers in bright lines.
    color += lerp(shimmer, Palette[4].rgb, 0.3) * saturate(hollow * Source[1].w) * (0.35 + 1.6 * sound);
    const float gloss = Gloss(normal, float3(-0.55, -0.7, 0.7), 60) + 0.5 * Gloss(normal, float3(0.7, 0.35, 0.9), 24);
    color += lerp(shimmer, Palette[4].rgb, 0.7) * gloss * Source[2].z;

    Fresh[id.xy] = float4(Sound(color), 1);
    Motion[id.xy] = velocity / Shown * StepShare;
}
