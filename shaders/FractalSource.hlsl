// Source: an endless dive. Every level is a Julia set, and the next level lies inside it. Since each of them is
// calculated around its own center, nothing ever gets too small for the numbers. See FractalRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float LevelSize = 3.6;
static const int Rounds = 72;

float2 Times(float2 a, float2 b)
{
    return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

float2 Divided(float2 a, float2 b)
{
    return float2(dot(a, b), a.y * b.x - a.x * b.y) / max(dot(b, b), 1e-20);
}

// Close to the edge of the sets that hang together, where the shapes are richest, and near a fraction of a whole turn:
// that many spirals meet in every point.
float2 ShapeOf(int level)
{
    const float3 chance = Hash(uint3((uint)(level + 100000), (uint)Source[1].y, 11));
    const float wobble = Source[2].x * sin(Source[0].z * (0.5 + chance.y) + chance.z * 6.3);
    const float arms = 3 + floor(chance.x * 6);
    const float angle = 6.28318 * (1 + floor(chance.y * (arms - 1))) / arms + (chance.z - 0.5) * 0.35 + wobble;
    const float reach = lerp(0.93, 0.985, chance.y) + Source[2].y;
    const float2 mu = min(reach, 0.992) * float2(cos(angle), sin(angle));
    // Now and then from the round part beside it, where everything forks in two like lightning.
    return chance.x > 0.72 ? float2(-1, 0) + mu / 4 : mu / 2 - Times(mu, mu) / 4;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    const float away = length(screen) + 1e-4;
    // Winds up toward the center. Looks the same on every level.
    const float winding = Source[0].y + Source[1].x * log(away);
    float2 turn;
    sincos(winding, turn.x, turn.y);
    const float2 place = float2(screen.x * turn.y - screen.y * turn.x, screen.x * turn.x + screen.y * turn.y);
    const int first = (int)floor(Source[0].x);
    const float within = Source[0].x - first;

    float3 color = 0;
    float distances = 1;
    bool isFound = false;
    for (int layer = -1; layer < 5 && !isFound; ++layer)
    {
        const int level = first + layer;
        const float scale = pow(LevelSize, layer - within);
        const float3 chance = Hash(uint3((uint)(level + 100000), (uint)Source[1].y, 5));
        float2 levelTurn;
        sincos(chance.x * 6.28318, levelTurn.x, levelTurn.y);
        float2 z = scale * float2(place.x * levelTurn.y - place.y * levelTurn.x, place.x * levelTurn.x + place.y * levelTurn.y);
        const float2 c = ShapeOf(level);
        float2 slope = float2(1, 0);
        float trap = 10;
        int round = 0;
        float ribbons = 0;
        float lastRibbon = 0;
        for (; round < Rounds && dot(z, z) < 400; ++round)
        {
            slope = 2 * Times(z, slope);
            z = Times(z, z) + c;
            lastRibbon = 0.5 + 0.5 * sin(atan2(z.y, z.x) * Source[4].x + Source[4].y);
            ribbons += lastRibbon;
            trap = min(trap, abs(dot(z, normalize(c + 1e-4))));
        }
        if (dot(z, z) < 400)
        {
            // Inside, one looks through to the next level.
            continue;
        }
        isFound = true;
        const float size = length(z);
        const float smoothRound = round - log2(log(size) / log(20.0));
        // The way of the numbers, as an average that flows on from round to round.
        const float before = (ribbons - lastRibbon) / max(round - 1, 1);
        const float ribbon = lerp(before, ribbons / max(round, 1), saturate(smoothRound - round + 1));
        const float distance = 0.5 * size * log(size) / max(length(slope), 1e-6);
        const float pixel = scale / Size.y;
        // Light from the side, as if every line of equal height were a step.
        const float2 normal = normalize(Divided(z, slope) + 1e-9);
        const float2 back = float2(normal.x * levelTurn.y + normal.y * levelTurn.x, -normal.x * levelTurn.x + normal.y * levelTurn.y);
        const float light = saturate(0.5 + 0.5 * dot(back, normalize(float2(-0.6, 0.75))));

        const float tone = saturate(frac(chance.y + smoothRound * 0.055));
        const float sound = SoundAt(tone, 0.05 + (layer + 1 - within) * 0.12);
        const float hue = chance.z + smoothRound * Source[2].z + Source[1].z;
        const float band = 0.5 + 0.5 * cos(smoothRound * 1.35);
        const float3 base = PaletteAt(hue + 0.35 * ribbon);
        color = base * (0.05 + 0.6 * light * light) * (0.25 + 0.75 * band) * (0.15 + 1.9 * ribbon * ribbon) * (0.4 + 1.1 * sound);
        // Threads through the middle of every branch.
        color += PaletteAt(hue + 0.4) * exp(-trap * 26) * (0.15 + 1.2 * sound * sound + Source[2].w);
        // The border burns, and what is finer than a pixel melts into it.
        const float glow = exp(-distance / (scale * 0.012)) + 0.35 * exp(-distance / (scale * 0.05));
        const float burning = 0.22 + 1.1 * SoundAt(chance.x, 0.1) + Source[3].x;
        const float3 fire = lerp(PaletteAt(chance.z + 0.55), Palette[4].rgb, 0.22);
        color = lerp(color, fire * 0.6 * burning, exp(-distance / (pixel * 1.5)));
        color += fire * glow * burning * 0.75;
        // Far levels lie in the dark, and come out of it when they are reached.
        const float deep = max(layer - within, 0);
        color *= exp(-deep * Source[3].y);
        distances = 1 + deep;
    }
    // At the end there is light.
    const float end = exp(-away * away * 90);
    color += lerp(PaletteAt(Source[1].z + 0.5), Palette[4].rgb, 0.4) * end * (0.12 + Source[3].z);

    Fresh[id.xy] = float4(Sound(color), 1);
    const float2 way = Source[1].w * screen + Source[3].w * float2(screen.y, -screen.x);
    Motion[id.xy] = way / float2(Aspect(), 1);
}
