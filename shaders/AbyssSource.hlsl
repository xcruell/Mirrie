// Source: glowing jellyfish in the deep sea, drawn as light because one sees through them. See AbyssRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const int Jellies = 6;

float DirectionOf(int jelly)
{
    return jelly < 4 ? Source[7][min(jelly, 3)] : Source[8][clamp(jelly - 4, 0, 1)];
}

float GlowOf(int jelly)
{
    return jelly < 4 ? Source[9][min(jelly, 3)] : Source[8][clamp(jelly - 2, 2, 3)];
}

float3 JellyLight(float2 screen, int jelly)
{
    const float4 values = Source[1 + jelly];
    float2 turn;
    sincos(DirectionOf(jelly), turn.x, turn.y);
    const float2 off = (screen - values.xy) / values.z;
    // Its top points to where it swims.
    const float2 place = float2(off.x * turn.y + off.y * turn.x, off.y * turn.y - off.x * turn.x);
    if (abs(place.x) > 2.6 || place.y < -1.6 || place.y > 6)
    {
        return 0;
    }
    // Pulls together quickly and opens slowly.
    const float beat = frac(values.w);
    const float closed = smoothstep(0, 0.14, beat) * smoothstep(0.85, 0.14, beat);
    const float width = 1.06 - 0.3 * closed;
    const float height = 0.78 + 0.26 * closed;
    const float glow = GlowOf(jelly);
    const float hue = Source[0].z + jelly * 0.29;
    const float3 skin = PaletteAt(hue);
    const float3 bright = lerp(PaletteAt(hue + 0.3), Palette[4].rgb, 0.25);
    const float distance = values.z * 6;
    float3 light = 0;

    // The bell, whose hem waves.
    const float hem = 0.1 * sin(place.x / width * 14 + jelly) * smoothstep(1, 0.3, abs(place.x) / width) + 0.12 - 0.3 * closed * pow(place.x / width, 2);
    const float2 dome = float2(place.x / width, min(place.y - hem, 0) / height);
    const float rim = length(dome);
    const float below = smoothstep(0.1, -0.03, place.y - hem);
    const float inside = smoothstep(1.02, 0.96, rim) * below;
    const float shell = exp(-pow((rim - 0.95) * 15, 2)) * below;
    // Ribs run from the top to the hem.
    const float across = place.x / width / max(sqrt(max(1 - dome.y * dome.y, 0.02)), 0.1);
    const float ribs = pow(0.5 + 0.5 * cos(asin(clamp(across, -1, 1)) * 16), 8);
    const float4 flesh = Clouds(float3(place * 1.7 + jelly * 5, Source[0].x * 0.15), 3);
    const float sound = SoundAt(saturate(rim * 0.85), 0.03 + 0.12 * rim);
    light += skin * inside * (0.05 + 0.16 * rim * rim + 0.12 * saturate(flesh.x + 0.3)) * (0.6 + 0.9 * glow);
    light += bright * inside * ribs * (0.03 + 0.45 * sound * sound) * (0.3 + glow);
    light += lerp(skin, bright, 0.5) * shell * (0.22 + 0.9 * glow);
    light += bright * exp(-pow((place.y - hem) * 16, 2)) * smoothstep(1, 0.93, abs(place.x) / width) * (0.12 + 0.5 * glow);
    // Four rings of organs shine through.
    const float2 organ = float2(abs(place.x) - 0.24, place.y + 0.36 * height);
    light += PaletteAt(hue + 0.55) * exp(-pow((length(organ * float2(1, 1.5)) - 0.17) * 20, 2)) * inside * (0.12 + 0.7 * glow);

    // Threads trail behind, each with its own swing.
    const float deep = place.y - hem;
    if (deep > -0.05)
    {
        for (int thread = 0; thread < 9; ++thread)
        {
            const float3 chance = Hash(uint3(thread, jelly, 5));
            const float start = (thread / 8.0 - 0.5) * 1.8 * width;
            const float swing = (0.06 + 0.13 * deep) * sin(deep * (1.4 + chance.x) - Source[0].x * (1.1 + 0.5 * chance.y) - values.w * 3 + chance.z * 6);
            const float middle = start * (1 - 0.09 * deep) + swing;
            const float span = 2.4 + 3 * chance.x;
            const float fade = smoothstep(span, 0, deep) * smoothstep(-0.05, 0.05, deep);
            const float side = place.x - middle;
            // Light runs down the threads with the music.
            const float run = SoundAt(chance.y, deep * 0.22);
            light += lerp(skin, bright, chance.z) * exp(-side * side * 2600 * min(distance, 1)) * fade * (0.08 + 0.35 * glow + 1.1 * run * run);
        }
        // Broad arms in the middle, frilled like lace.
        const float ripple = 0.16 * NoiseAt(float3(deep * 2.2 - Source[0].x * 0.5, jelly * 3, place.x * 3)).x;
        const float arm = abs(abs(place.x + 0.18 * deep * sin(deep * 1.3 - Source[0].x * 0.9 + jelly)) - 0.12) - ripple;
        light += lerp(skin, bright, 0.35) * exp(-arm * arm * 170) * smoothstep(2.6, 0, deep) * smoothstep(-0.05, 0.1, deep) * (0.05 + 0.2 * glow) * (1 + 0.8 * flesh.y);
    }
    // Small ones are far away, behind much water.
    return light * smoothstep(0.02, 0.12, values.z) * 1.7;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    const float time = Source[0].x;
    // The last daylight comes from far above.
    const float2 above = float2(0.25 * sin(time * 0.02), -1.05);
    const float2 way = screen - above;
    const float angle = atan2(way.x, way.y);
    const float shafts = pow(saturate(0.5 + 0.8 * NoiseAt(float3(angle * 5, time * 0.07, 2)).x + 0.4 * NoiseAt(float3(angle * 13, time * 0.11, 4)).y), 3);
    const float4 water = Clouds(float3(screen * 1.3, time * 0.05), 3);
    float3 color = Palette[0].rgb * (0.3 + 0.5 * water.x);
    color += PaletteAt(Source[0].z + 0.6) * (0.012 + 0.03 * saturate(0.5 + water.y)) * Source[0].w;
    color += PaletteAt(Source[0].z + 0.65) * shafts * exp(-length(way) * 1.7) * 0.75 * Source[0].y;
    for (int jelly = 0; jelly < Jellies; ++jelly)
    {
        color += JellyLight(screen, jelly);
    }
    // Tiny animals that light up when a tone reaches them.
    const float2 swarm = screen * 16 + 1.6 * NoiseAt(float3(screen * 1.4, time * 0.12)).xy + float2(0, time * 0.12);
    const float3 chance = Hash(uint3((int2)floor(swarm) + 4096, 31));
    const float dot2 = length(frac(swarm) - 0.25 - 0.5 * chance.xy);
    color += PaletteAt(Source[0].z + chance.x) * step(0.8, chance.z) * exp(-dot2 * dot2 * 420) * (0.05 + 1.8 * pow(SoundAt(chance.y, 0.1), 3));

    Fresh[id.xy] = float4(Sound(color), 1);
    Motion[id.xy] = 0;
}
