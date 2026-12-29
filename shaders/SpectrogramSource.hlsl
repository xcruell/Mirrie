// Source: what was just heard, written down as glowing traces: which tone, how long ago, how strong. The sheet it is
// written on is flat, bent to rings, or lies on the ground up to the horizon. See SpectrogramRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

// Finer than the bands that other styles listen to, and as it was measured.
Texture2D<float> ToneHistory : register(t2);
RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

float ToneAt(float tone, float secondsAgo)
{
    float2 size;
    ToneHistory.GetDimensions(size.x, size.y);
    const float2 place = float2(0.5 + saturate(tone) * (size.x - 1), Step - 0.5 + StepShare - clamp(secondsAgo * 60, 0, size.y - 2));
    return ToneHistory.SampleLevel(Tiled, place / size, 0);
}

// The tone, and how many seconds ago it was.
float2 PlaceOn(float2 screen)
{
    const float span = Source[0].y;
    const float2 flat = float2(0.5 - screen.y * 1.02, (0.5 - screen.x / Aspect()) * span);
    float2 turn;
    sincos(Source[1].w, turn.x, turn.y);
    const float2 turned = float2(screen.x * turn.y - screen.y * turn.x, screen.x * turn.x + screen.y * turn.y);
    const float2 rings = float2(abs(atan2(turned.x, turned.y)) / 3.14159, max(length(screen) - 0.05, 0) * span * 0.95);
    // Ground and sky, which meet at the horizon.
    const float low = abs(screen.y - 0.06 * sin(Source[0].x * 0.13)) + 0.012;
    const float depth = 0.09 / low;
    const float2 ground = float2(0.5 + screen.x * depth * 1.35, (depth - 0.16) * span * 0.75);
    return Source[1].x * flat + Source[1].y * rings + Source[1].z * ground;
}

float HeightAt(float2 place)
{
    const float outside = max(abs(place.x - 0.5) - 0.5, 0);
    // Even silence has a little noise.
    const float2 grain = NoiseAt(float3(place.x * 52, (Source[0].x - place.y) * 9, 2)).xy;
    const float noise = 0.27 * saturate(0.45 + grain.x) + 0.16 * NoiseAt(float3(place.x * 5, (Source[0].x - place.y) * 0.9, 6)).x;
    // What stands out among its neighbors is a tone. The rest is only the breath around it.
    static const float Neighbor = 5.0 / 128;
    const float own = ToneAt(place.x, place.y);
    const float around = (ToneAt(place.x - Neighbor, place.y) + ToneAt(place.x + Neighbor, place.y) + ToneAt(place.x - 2 * Neighbor, place.y) + ToneAt(place.x + 2 * Neighbor, place.y)) / 4;
    const float tone = saturate(0.62 * own * own + 1.5 * max(own - around, 0) * own);
    return max(tone, noise) * exp(-outside * 9);
}

// From the dark over all colors of the palette to white, like heat.
float3 Heat(float strength, float shift)
{
    const float3 low = PaletteAt(Source[0].z + shift);
    const float3 middle = PaletteAt(Source[0].z + shift + 0.28);
    const float3 high = PaletteAt(Source[0].z + shift + 0.55);
    float3 color = low * smoothstep(0.02, 0.4, strength) * 0.3;
    color = lerp(color, middle * 0.75, smoothstep(0.3, 0.65, strength));
    color = lerp(color, high * 1.7, smoothstep(0.6, 0.86, strength));
    return lerp(color, Palette[4].rgb * 3, smoothstep(0.86, 1, strength) * 0.75);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    float2 screen = ToCenter(uv);
    screen += Source[2].y * NoiseAt(float3(screen * 1.7, Source[0].x * 0.3)).xy;
    const float2 pixel = float2(1.5 / Size.y, 0);
    const float2 place = PlaceOn(screen);
    const float height = HeightAt(place);
    // Strong tones stand out of the sheet and catch light from the left.
    const float2 slope = float2(HeightAt(PlaceOn(screen + pixel.xy)) - height, HeightAt(PlaceOn(screen + pixel.yx)) - height);
    const float3 normal = normalize(float3(-slope * 5 * Source[0].w, 1));
    const float light = saturate(dot(normal, normalize(float3(-0.55, -0.6, 0.6))));

    const float ago = max(place.y, 0);
    const float fading = exp(-ago * 0.2) * smoothstep(8.4, 6.5, ago);
    float3 color = Heat(height * Source[2].x, 0.12 * place.x - ago * 0.02) * (0.45 + 0.95 * light) * fading;
    color += Palette[4].rgb * pow(light, 30) * height * height * 0.6 * fading;
    // Every octave has a thin line, and what is written right now burns.
    const float octave = abs(frac(place.x * 9) - 0.5);
    color += PaletteAt(Source[0].z + 0.6) * exp(-pow((0.5 - octave) * 60, 2)) * 0.02 * fading;
    color += PaletteAt(Source[0].z + 0.45) * exp(-ago * 26) * (0.04 + 1.5 * height * height + 0.12 * Source[2].z) * step(0, place.y);
    color += Palette[0].rgb * 0.5 + PaletteAt(Source[0].z + 0.3 + 0.2 * place.x) * 0.012;
    // The horizon glows with everything that lies behind it.
    color += PaletteAt(Source[0].z + 0.3) * Source[1].z * exp(-abs(screen.y) * 26) * (0.12 + 0.25 * SoundAt(saturate(0.5 + screen.x * 0.5), 0.2));
    // High tones make single dots flash.
    const float3 chance = Hash(uint3((int2)floor(float2(place.x * 128, (Source[0].x - place.y) * 60)) + 9000, 3));
    color += Palette[4].rgb * step(0.985, chance.x) * height * Source[2].w * 0.8;

    Fresh[id.xy] = float4(Sound(color), 1);
    // The sheet only runs in one direction where it is flat. Elsewhere, the picture is young enough.
    const float flatWay = -Aspect() / Source[0].y / 60;
    const float ringWay = 1 / (Source[0].y * 0.95) / 60;
    Motion[id.xy] = (Source[1].x * float2(flatWay, 0) + Source[1].y * normalize(screen + 1e-5) * ringWay) / float2(Aspect(), 1) * StepShare;
}
