// Source: a bath of black, mirroring liquid. Magnets below pull it up, and it stands in spikes on a grid of hexagons, as
// real ferrofluid does. See FerrofluidRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float Widening = 0.6;
static const float Highest = 1.7;

float PullAt(float2 place)
{
    float pull = 0;
    for (int magnet = 1; magnet < 4; ++magnet)
    {
        const float2 off = place - Source[magnet].xy;
        pull += Source[magnet].z * exp(-dot(off, off) / (Source[magnet].w * Source[magnet].w));
    }
    return pull;
}

// The middle of the hexagon around the place.
float2 HexagonAt(float2 place, float size)
{
    const float2 step = float2(1, 1.7320508) * size;
    const float2 first = (floor(place / step) + 0.5) * step;
    const float2 second = floor(place / step + 0.5) * step;
    const float2 a = place - first;
    const float2 b = place - second;
    return dot(a, a) < dot(b, b) ? first : second;
}

// One spike for each hexagon, wide at the foot and sharp at the tip.
float SpikeAt(float2 place)
{
    const float size = Source[0].z;
    const float2 middle = HexagonAt(place, size);
    const float there = PullAt(middle);
    const float tone = Hash(uint3((int2)round(middle / size * 2) + 4096, 13)).x;
    const float sound = SoundAt(tone * 0.9, 0.02 + 0.1 * length(middle));
    const float near = saturate(1 - length(place - middle) / (0.5 * size));
    return near * near * (0.45 + 0.55 * near) * smoothstep(0.12, 0.5, there) * there * (0.45 + 1.7 * sound);
}

float HeightAt(float2 place)
{
    const float pull = PullAt(place);
    float height = 0.5 * pull * Source[0].y + 0.012 * NoiseAt(float3(place * 1.5, Source[0].x * 0.5)).x;
    // Far from the magnets, no spike can stand.
    [branch] if (pull > 0.02)
    {
        height += SpikeAt(place) * Source[0].y;
    }
    // However strong the magnets are, it never leaves the bath.
    return Highest * (1 - exp(-max(height, 0) / Highest));
}

// The lights of the room, which only show as reflections: long lamps, and a glow at the horizon.
float3 RoomAt(float3 direction)
{
    const float around = atan2(direction.x, direction.z);
    const float turn = Source[0].x * 0.11;
    float3 color = Palette[0].rgb * 0.12;
    const float first = 0.75 * smoothstep(0.7, 1.0, cos(around * 2 + turn)) * smoothstep(0.02, 0.5, direction.y) * smoothstep(0.95, 0.75, direction.y);
    const float second = 0.8 * smoothstep(0.8, 1.0, cos(around * 3 - turn * 1.7 + 1)) * smoothstep(0.25, 0.4, direction.y);
    const float third = smoothstep(0.07, 0, abs(direction.y - 0.62 - 0.06 * sin(around * 2)));
    color += PaletteAt(Source[0].w + 0.05) * first * (0.7 + 1.6 * SoundAt(0.15, 0.05));
    color += PaletteAt(Source[0].w + 0.45) * second * (0.7 + 1.8 * SoundAt(0.5, 0.05));
    color += lerp(PaletteAt(Source[0].w + 0.75), Palette[4].rgb, 0.4) * third * (0.5 + 1.8 * SoundAt(0.8, 0.05));
    color += PaletteAt(Source[0].w + 0.3 + around * 0.08) * exp(-abs(direction.y) * 7) * 0.28;
    return color * Source[5].x;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv) * 2 * Widening;
    const float4 view = Source[4];
    const float3 eye = view.z * float3(sin(view.x) * cos(view.y), sin(view.y), cos(view.x) * cos(view.y));
    const float3 forward = normalize(float3(0, 0.25, 0) - eye);
    const float3 right = normalize(cross(float3(0, 1, 0), forward));
    const float3 up = cross(forward, right);
    const float3 direction = normalize(forward + right * screen.x - up * screen.y);

    float3 color = RoomAt(direction) * 0.25 + Palette[0].rgb * 0.2;
    if (direction.y < -0.01)
    {
        float distance = max((min(Highest, eye.y) - eye.y) / direction.y, 0);
        const float end = -eye.y / direction.y;
        float above = 0;
        float stride = 0;
        for (int round = 0; round < 128; ++round)
        {
            const float3 place = eye + direction * distance;
            above = place.y - HeightAt(place.xz);
            if (above < 0.001 * distance)
            {
                break;
            }
            stride = clamp(above * 0.2, 0.004, 0.25);
            distance += stride;
        }
        // Halves the last stride a few times, or thin spikes would show steps.
        for (int half = 0; half < 5; ++half)
        {
            stride *= 0.5;
            const float3 place = eye + direction * distance;
            distance += place.y < HeightAt(place.xz) ? -stride : stride * 0.2;
        }
        const float3 place = eye + direction * distance;
        const float reach = 0.0025 + 0.0012 * distance;
        const float3 normal = normalize(float3(HeightAt(place.xz - float2(reach, 0)) - HeightAt(place.xz + float2(reach, 0)), 2 * reach,
                                               HeightAt(place.xz - float2(0, reach)) - HeightAt(place.xz + float2(0, reach))));
        const float3 mirrored = reflect(direction, normal);
        const float facing = saturate(dot(normal, -direction));
        const float fresnel = 0.16 + 0.84 * pow(1 - facing, 4);
        // Between the spikes it is dark.
        const float open = saturate(0.25 + 1.5 * place.y / max(Source[0].y, 0.1)) * lerp(1, 0.5 + 0.5 * normal.y, 0.6);
        float3 surface = RoomAt(normalize(float3(mirrored.x, abs(mirrored.y), mirrored.z))) * fresnel * 2.6 * lerp(open, 1, 0.35);
        // A film of oil shimmers where one looks along it.
        surface += PaletteAt(Source[0].w + facing * 1.4 + place.y) * pow(1 - facing, 3) * 0.16 * (0.4 + SoundAt(facing, 0.05));
        const float tip = smoothstep(1.1, 2.6, place.y / max(Source[0].y, 0.15));
        surface += lerp(PaletteAt(Source[0].w + 0.55), Palette[4].rgb, 0.4) * tip * (0.03 + 0.5 * Source[5].y + 0.12 * Source[5].z);
        color = lerp(surface, color, 1 - exp(-pow(max(min(distance, end + 1) - view.z, 0) * 0.17, 2)));
    }
    Fresh[id.xy] = float4(Sound(color), 1);
    Motion[id.xy] = 0;
}
