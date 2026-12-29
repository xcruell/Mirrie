// Source: an old video synthesizer. Waves that close to rings, and bars of color behind them. The echoes come from the feedback, like from a camera that films its own screen. See SignalRules.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

// How far the ring is from its middle in this direction. Leaves some room for corners and waves.
float RingAt(float angle)
{
    const float shape = 1 + Source[1].y * cos(angle * Source[1].x) + 0.5 * Source[1].y * cos(angle * Source[1].x * 2 + Source[0].x);
    const float tone = abs(frac(angle / 6.28318 * Source[1].w) - 0.5) * 2;
    return Source[1].z * shape + Source[2].x * (SoundAt(tone, 0.02) - 0.35) * (0.6 + 0.4 * sin(angle * 9 + Source[0].x * 3));
}

float Thread(float off)
{
    return exp(-off * off * 60000) * 2.6 + exp(-off * 130) * 0.75 + 0.09 * exp(-off * 16);
}

float3 RingLight(float2 place, float shift)
{
    const float angle = atan2(place.y, place.x);
    const float reach = 0.01;
    const float ring = RingAt(angle);
    // Measured straight to the line, so that it stays equally thick where it is steep.
    const float steep = (RingAt(angle + reach) - ring) / reach / max(length(place), 0.05);
    const float off = abs(length(place) - ring) / sqrt(1 + steep * steep);
    return lerp(PaletteAt(angle / 6.28318 + Source[3].w + 0.2 + shift), Palette[4].rgb, 0.25) * Thread(off);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);

    // Oscillators that run against each other.
    const float2 bent = screen + 0.12 * NoiseAt(float3(screen * 1.6, Source[0].x * 0.12)).xy;
    const float first = sin(bent.x * Source[3].x + Source[0].x * 0.7 + 2.2 * sin(bent.y * Source[3].y + Source[0].x * 0.31));
    const float second = sin(length(bent - float2(0.35 * sin(Source[0].x * 0.17), 0.2)) * Source[3].z - Source[0].x * 0.9);
    const float mixed = first * second;
    const float sound = SoundAt(saturate(0.5 + 0.4 * second), 0.05 + abs(bent.y) * 0.3);
    float3 color = PaletteAt(mixed * 0.32 + Source[3].w) * pow(saturate(0.5 + 0.5 * mixed), 3) * (0.05 + 0.5 * sound * sound) * Source[2].w;

    const float2 place = screen - Source[4].xy;
    float2 turn;
    sincos(Source[0].y, turn.x, turn.y);
    const float2 turned = float2(place.x * turn.y - place.y * turn.x, place.x * turn.x + place.y * turn.y);
    color += RingLight(turned, 0) * Source[4].z;
    // A smaller one inside turns the other way, and a wave across the whole picture comes and goes.
    color += RingLight(float2(-turned.x, turned.y) * 2.3, 0.35) * Source[4].z * saturate(Source[2].y - 0.6);
    const float wave = 0.2 * sin(turned.x * 5 + Source[0].x) * SoundAt(abs(turned.x) * 0.9, 0.03) + 0.05 * sin(turned.x * 23 - Source[0].x * 2.2);
    const float across = abs(turned.y - wave) * 0.6;
    color += PaletteAt(turned.x * 0.5 + Source[3].w + 0.5) * Thread(across) * Source[4].z * smoothstep(0.55, 0.8, Source[2].z);
    // High tones sparkle on the lines.
    color *= 1 + Source[4].w * pow(saturate(NoiseAt(float3(screen * 40, Source[0].x * 3)).x), 2) * 4;

    Fresh[id.xy] = float4(Sound(color), 1);
    Motion[id.xy] = 0;
}
