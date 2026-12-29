// Source: a battle between two fleets. Ships, bolts and blasts have fixed ways that only depend on the time, so nothing has
// to be remembered. See WarRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"
#include "Space.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float Widening = 0.55;
static const int Ships = 4;
static const int Bolts = 16;
static const float Farthest = 60;

struct Camera
{
    float3 place;
    float3 right;
    float3 up;
    float3 forward;
};

Camera CameraAt(float time)
{
    const float3 chance = Hash(uint3((uint)Source[0].y, 1, 77));
    const float angle = chance.x * 6.28318 + time * 0.045 * (chance.y < 0.5 ? -1 : 1);
    const float away = 11.5 + 4.5 * sin(time * 0.061 + chance.z * 6);
    Camera camera;
    camera.place = float3(sin(angle) * away, 3.4 + 2.2 * sin(time * 0.05 + chance.y * 6), cos(angle) * away);
    const float3 aim = float3(2.5 * sin(time * 0.041), 0.6 * sin(time * 0.07), 2.5 * cos(time * 0.037));
    camera.forward = normalize(aim - camera.place);
    float2 roll;
    sincos(0.22 * sin(time * 0.043 + chance.x * 9), roll.x, roll.y);
    const float3 right = normalize(cross(float3(0, 1, 0), camera.forward));
    const float3 up = cross(camera.forward, right);
    camera.right = right * roll.y + up * roll.x;
    camera.up = up * roll.y - right * roll.x;
    return camera;
}

float3 ShipPlace(int ship, float time)
{
    const float3 chance = Hash(uint3((uint)Source[0].y, ship, 5));
    const float side = (ship & 1) == 0 ? -1 : 1;
    const float row = ship < 2 ? -1 : 1;
    return float3(side * (5 + 2 * chance.x) + 1.1 * sin(time * 0.06 + chance.y * 6), 2.4 * (chance.z - 0.5) + 0.5 * sin(time * 0.083 + ship),
                  row * (3.4 + 1.5 * chance.y) + 2.2 * sin(time * 0.05 + chance.x * 6));
}

float2 CourseOf(int ship)
{
    const float3 chance = Hash(uint3((uint)Source[0].y, ship, 9));
    float2 turn;
    sincos(((ship & 1) == 0 ? 0.35 : -0.35 + 3.1416) + (chance.x - 0.5) * 0.9, turn.x, turn.y);
    return turn;
}

// Into the space of the ship, whose bow points to z.
float3 ToShip(float3 place, int ship)
{
    const float2 turn = CourseOf(ship);
    return float3(place.x * turn.y - place.z * turn.x, place.y, place.x * turn.x + place.z * turn.y);
}

float3 FromShip(float3 place, int ship)
{
    const float2 turn = CourseOf(ship);
    return float3(place.x * turn.y + place.z * turn.x, place.y, -place.x * turn.x + place.z * turn.y);
}

float Box(float3 place, float3 size)
{
    const float3 off = abs(place) - size;
    return length(max(off, 0)) + min(max(off.x, max(off.y, off.z)), 0);
}

// The hull of a ship in its own space.
float Hull(float3 place, int ship)
{
    const float slender = (ship & 1) == 0 ? 1 : 0.72;
    // Narrow at the bow.
    const float width = lerp(0.95, 0.22, saturate(place.z / 6.4 + 0.5)) * slender;
    float hull = Box(place, float3(width, 0.24 + 0.1 * slender, 3.1));
    hull = max(hull, abs(place.x) * 0.45 + abs(place.y) - 0.5);
    hull = min(hull, Box(place - float3(0, 0.45, -1.7), float3(0.3, 0.32, 0.55)));
    hull = min(hull, Box(place - float3(0, 0.82, -1.9), float3(0.5, 0.07, 0.16)));
    const float3 mirrored = float3(abs(place.x), place.yz);
    hull = min(hull, Box(mirrored - float3(width + 0.25, -0.05, -1.6), float3(0.2, 0.13, 1.1)));
    hull = min(hull, max(length(mirrored.xy - float2(0.42, 0)) - 0.24, abs(place.z + 3.2) - 0.25));
    // Plates and pipes everywhere.
    const float2 plate = floor(place.xz * float2(5, 2.6));
    const float3 chance = Hash(uint3((int2)plate + 4096, ship));
    return hull - 0.045 * chance.x - 0.02 * step(0.7, chance.y);
}

// The nearest ship along the way, in x its distance and in y which one it is. Only those in passed can be hit.
float2 Nearest(float3 place, float3 ships[Ships], uint passed)
{
    float2 nearest = float2(100, 0);
    [loop] for (int ship = 0; ship < Ships; ++ship)
    {
        if ((passed >> ship & 1) == 0)
        {
            continue;
        }
        const float3 off = place - ships[ship];
        const float around = length(off) - 3.7;
        const float distance = around > 0.4 ? around : Hull(ToShip(off, ship), ship);
        if (distance < nearest.x)
        {
            nearest = float2(distance, ship);
        }
    }
    return nearest;
}

// How close the way of the light passes to a line, and in y how far away that is.
float2 PassAt(float3 start, float3 direction, float3 from, float3 to)
{
    const float3 along = to - from;
    const float3 off = start - from;
    const float a = dot(direction, along);
    const float b = dot(along, along);
    const float c = dot(direction, off);
    const float d = dot(along, off);
    const float share = saturate((d - a * c) / max(b - a * a, 1e-4));
    const float3 closest = from + along * share;
    const float far = max(dot(closest - start, direction), 0);
    return float2(length(start + direction * far - closest), far);
}

float3 SideColor(float side)
{
    return PaletteAt(Source[0].w + 0.12 + 0.5 * side);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float time = Source[0].x;
    const float2 shake = Source[1].y * NoiseAt(float3(time * 9, 3, 5)).xy;
    const float2 screen = (ToCenter(uv) + shake) * 2 * Widening;
    const Camera camera = CameraAt(time);
    const float3 direction = normalize(camera.forward + camera.right * screen.x - camera.up * screen.y);

    float3 ships[Ships];
    for (int ship = 0; ship < Ships; ++ship)
    {
        ships[ship] = ShipPlace(ship, time);
    }
    // Where it burns, and how brightly.
    float4 blasts[4];
    for (int blast = 0; blast < 4; ++blast)
    {
        const float4 values = Source[3 + blast];
        const float3 chance = Hash(uint3((uint)values.y, 21, 3)) - 0.5;
        blasts[blast] = float4(ships[(int)values.x] + chance * float3(2.6, 1.3, 4.5), values.z * pow(1 - values.w, 2) * smoothstep(0, 0.04, values.w));
    }

    // Most of the light passes no ship at all, so it is enough to follow the rest, from the first ship to the last.
    static const float Reach = 3.7;
    uint passed = 0;
    float distance = Farthest;
    float last = 0;
    for (int near = 0; near < Ships; ++near)
    {
        const float3 off = ships[near] - camera.place;
        const float middle = dot(off, direction);
        const float half = Reach * Reach - dot(off, off) + middle * middle;
        if (half > 0 && middle + sqrt(half) > 0)
        {
            passed |= 1u << near;
            distance = min(distance, max(middle - sqrt(half), 0.5));
            last = max(last, middle + sqrt(half));
        }
    }
    float2 nearest = 100;
    bool isHit = false;
    for (int stride = 0; stride < 80 && distance < last; ++stride)
    {
        nearest = Nearest(camera.place + direction * distance, ships, passed);
        if (nearest.x < 0.0015 * distance)
        {
            isHit = true;
            break;
        }
        distance += nearest.x * 0.75;
    }

    float3 color;
    if (isHit)
    {
        const int number = (int)nearest.y;
        const float3 place = camera.place + direction * distance;
        const float3 own = ToShip(place - ships[number], number);
        const float reach = 0.004 * max(distance * 0.35, 1);
        const float here = Hull(own, number);
        const float3 slope = float3(Hull(own + float3(reach, 0, 0), number), Hull(own + float3(0, reach, 0), number), Hull(own + float3(0, 0, reach), number)) - here;
        const float3 normal = normalize(FromShip(slope, number));
        const float3 sun = normalize(float3(0.6, 0.55, -0.4));
        const float facing = pow(1 - saturate(dot(normal, -direction)), 3);
        const float side = (number & 1);
        const float3 chance = Hash(uint3((int3)floor(own * float3(6, 9, 4)) + 4096));
        const float3 paint = lerp(0.3, SideColor(side), 0.5) * (0.6 + 0.4 * chance.x);
        color = paint * (0.5 * saturate(dot(normal, sun)) * Palette[4].rgb + 0.1 * PaletteAt(Source[0].w + 0.7) * (0.6 - 0.4 * normal.y));
        color += SideColor(side) * facing * 0.35;
        for (int light = 0; light < 4; ++light)
        {
            const float3 way = blasts[light].xyz - place;
            const float away = dot(way, way);
            color += paint * PaletteAt(Source[0].w + 0.3) * saturate(0.3 + dot(normal, way) / sqrt(away)) * blasts[light].w * 14 / (1 + away);
        }
        // Windows, which listen, and engines.
        const float2 window = frac(own.zy * float2(9, 14));
        const float3 lamp = Hash(uint3((int2)floor(own.zy * float2(9, 14)) + 4096, number + 40));
        const float isLit = step(0.72, lamp.x) * step(0.35, window.x) * step(window.x, 0.75) * step(0.4, window.y) * step(window.y, 0.7) * smoothstep(0.5, 0.9, abs(normal.x) + 0.3 * abs(normal.z));
        color += lerp(Palette[4].rgb, SideColor(side), 0.4) * isLit * (0.35 + 2.4 * pow(SoundAt(lamp.y, 0.05), 2));
        color += SideColor(side) * smoothstep(-3.32, -3.44, own.z) * 5 * Source[2].y;
    }
    else
    {
        distance = Farthest;
        color = SpaceAt(direction, Source[2].z * (0.6 + 0.8 * Source[1].z), Source[0].w + Hash(uint3((uint)Source[0].y, 2, 2)).x * 5, time * 3);
    }

    for (int engine = 0; engine < Ships; ++engine)
    {
        // Light behind the engines.
        const float3 back = ships[engine] + FromShip(float3(0, 0, -3.4), engine);
        const float2 near = PassAt(camera.place, direction, back, back + FromShip(float3(0, 0, -0.9 - 1.3 * Source[2].y), engine));
        color += SideColor((engine & 1)) * step(near.y, distance + 0.4) * (0.0016 + 0.01 * Source[2].y) / (0.004 + near.x * near.x) * 0.35;
    }
    [loop] for (int bolt = 0; bolt < Bolts; ++bolt)
    {
        const float phase = Source[0].z + bolt * 0.377;
        const float number = floor(phase);
        const float way = phase - number;
        const float3 chance = Hash(uint3((uint)number, bolt, (uint)Source[0].y));
        const float3 more = Hash(uint3((uint)number, bolt, 99)) - 0.5;
        const int from = (int)(chance.x * 3.999);
        const int to = (from + (chance.y < 0.5 ? 1 : 3)) & 3;
        const float3 start = ships[from] + more * float3(1, 0.6, 3);
        const float3 end = ships[to] + more.zxy * float3(2.5, 1.5, 4);
        const float3 along = end - start;
        const float3 head = start + along * way * 1.1;
        const float2 near = PassAt(camera.place, direction, head - normalize(along) * 1.5 * min(way * 6, 1), head);
        const float strength = smoothstep(0, 0.05, way) * smoothstep(1, 0.9, way) * step(near.y, distance);
        const float thin = 0.00012 + 0.0000012 * near.y * near.y;
        color += lerp(SideColor((from & 1)), Palette[4].rgb, 0.7 * thin / (thin + near.x * near.x)) * strength * Source[2].x * (2.6 * thin / (thin + near.x * near.x) + 0.05 / (1 + near.x * near.x * 60));
    }
    [loop] for (int fire = 0; fire < 4; ++fire)
    {
        const float4 values = Source[3 + fire];
        const float age = values.w;
        if (age >= 1)
        {
            continue;
        }
        const float3 off = camera.place - blasts[fire].xyz;
        const float radius = (0.5 + 2.6 * values.z) * pow(saturate(age), 0.38);
        const float middle = -dot(off, direction);
        const float beside = sqrt(max(dot(off, off) - middle * middle, 0));
        if (middle > 0 && middle < distance + radius && beside < radius)
        {
            // Through the cloud of fire, which cools from outside.
            const float depth = sqrt(radius * radius - beside * beside);
            float open = 1;
            float3 light = 0;
            for (int slice = 0; slice < 9 && open > 0.05; ++slice)
            {
                const float along = middle - depth + 2 * depth * (slice + 0.5) / 9;
                if (along > distance)
                {
                    break;
                }
                const float3 place = (off + direction * along) / radius;
                const float inside = 1 - length(place);
                const float4 smoke = Clouds(place * 1.6 * (1 - 0.4 * age) + values.y * 0.37 - float3(0, age, 0), 4);
                const float dense = saturate(inside * 1.7 + smoke.x * 1.5 - 0.35 - 0.8 * age) * 0.6;
                const float heat = saturate(1.15 - 1.5 * age + 0.6 * inside + 0.8 * smoke.y);
                const float3 burning = lerp(PaletteAt(Source[0].w + 0.3) * 0.5, lerp(PaletteAt(Source[0].w + 0.45), Palette[4].rgb, 0.65 * heat), heat) * (0.08 + 2.4 * heat * heat * heat);
                light += burning * dense * open;
                open *= 1 - dense;
            }
            color = color * open + light;
        }
        // A thin shell runs ahead of it.
        const float shell = (1.4 + 7 * values.z) * pow(saturate(age), 0.6);
        const float rim = abs(beside - shell);
        color += PaletteAt(Source[0].w + 0.55) * exp(-rim * rim * 60) * pow(saturate(1 - age), 3) * values.z * 0.55 * step(middle, distance + shell) * step(0, middle);
    }
    Fresh[id.xy] = float4(Sound(color), 1);

    const Camera before = CameraAt(Source[1].x);
    const float3 way = camera.place + direction * distance - before.place;
    const float depth = max(dot(way, before.forward), 0.05);
    const float2 screenBefore = float2(dot(way, before.right), -dot(way, before.up)) / depth;
    Motion[id.xy] = Source[1].x > 0 ? clamp(uv + shake / float2(Aspect(), 1) - FromCenter(screenBefore / (2 * Widening)), -0.05, 0.05) * StepShare : 0;
}
