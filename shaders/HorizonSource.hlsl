// Source: a black hole. Every ray is followed on its bent way around it, after the equation for light near a mass that
// does not turn. See HorizonRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"
#include "Space.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float Widening = 0.62;

struct Camera
{
    float3 place;
    float3 right;
    float3 up;
    float3 forward;
};

// From time, way around, height and distance.
Camera CameraFrom(float4 values)
{
    Camera camera;
    const float2 around = float2(cos(values.y), sin(values.y));
    camera.place = values.w * float3(around.x * cos(values.z), sin(values.z), around.y * cos(values.z));
    // The hole is not always in the middle.
    const float3 aim = 1.3 * float3(sin(values.x * 0.05), 0.5 * sin(values.x * 0.037), cos(values.x * 0.043));
    camera.forward = normalize(aim - camera.place);
    float2 roll;
    sincos(Source[2].z, roll.x, roll.y);
    const float3 right = normalize(cross(float3(0, 1, 0), camera.forward));
    const float3 up = cross(camera.forward, right);
    camera.right = right * roll.y + up * roll.x;
    camera.up = up * roll.y - right * roll.x;
    return camera;
}

// How dense the disk is here. Matter closer to the hole circles faster, which would wind up any pattern without end, so
// two of them take turns.
float MatterAt(float2 place, float radius)
{
    static const float Length = 9;
    float matter = 0;
    for (int part = 0; part < 2; ++part)
    {
        const float phase = frac(Source[0].x / Length + part * 0.5);
        const float turned = -phase * Length * 3.2 / pow(radius, 1.5);
        float2 turn;
        sincos(turned, turn.x, turn.y);
        const float2 moved = float2(place.x * turn.y - place.y * turn.x, place.x * turn.x + place.y * turn.y);
        const float angle = atan2(moved.y, moved.x);
        const float4 streaks = Clouds(float3(moved * 0.55, radius * 1.9 + part * 7), 4);
        const float rings = NoiseAt(float3(radius * 3.4, cos(angle) * 0.7 + part * 5, sin(angle) * 0.7)).x;
        matter += (1 - abs(phase * 2 - 1)) * saturate(0.45 + 0.85 * streaks.x + 0.5 * rings);
    }
    return matter;
}

// Color and, in w, how much it hides.
float4 DiskAt(float3 place, float3 direction)
{
    const float radius = length(place.xz);
    const float within = (radius - Source[2].x) / (Source[2].y - Source[2].x);
    if (within < 0 || within > 1)
    {
        return 0;
    }
    const float matter = MatterAt(place.xz, radius) * smoothstep(0, 0.06, within) * smoothstep(1, 0.45, within);
    const float sound = SoundAt(within * 0.95, within * 0.5);
    // What comes toward the viewer is brighter.
    const float3 way = normalize(float3(-place.z, 0, place.x));
    const float toward = dot(way, -direction) * Source[3].y * 1.9 / sqrt(radius);
    const float boost = pow(max(1 + toward, 0.1), 3);
    const float angle = atan2(place.z, place.x);
    const float4 off = abs(frac((angle - Source[4]) / 6.28318 + 0.5) - 0.5) * 6.28318;
    const float flare = dot(exp(-off * off * 5), Source[5]) * smoothstep(0.7, 0.1, within);
    const float heat = pow(1 - within, 2);
    float3 color = lerp(PaletteAt(Source[3].w + 0.55 * within), Palette[4].rgb, 0.5 * heat);
    color *= matter * matter * (0.12 + 1.5 * heat + 2.1 * sound * sound + 2.5 * flare) * boost * Source[3].z;
    return float4(color, saturate(matter * 1.3));
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv) * 2 * Widening;
    const Camera camera = CameraFrom(Source[0]);
    const float3 start = normalize(camera.forward + camera.right * screen.x - camera.up * screen.y);

    float3 place = camera.place;
    float3 direction = start;
    const float3 spin = cross(place, direction);
    const float momentum = dot(spin, spin);
    float3 color = 0;
    float open = 1;
    float seen = 0;
    float passed = 0;
    float closest = 100;
    bool isCaught = false;
    for (int stride = 0; stride < 90; ++stride)
    {
        const float distance = length(place);
        closest = min(closest, distance);
        if (distance < 1)
        {
            isCaught = true;
            break;
        }
        if (distance > Source[0].w + 6 && dot(place, direction) > 0)
        {
            break;
        }
        const float forward = clamp(0.13 * (distance - 0.7), 0.03, 1.1);
        direction += -1.5 * momentum * place / pow(distance, 5) * forward;
        const float3 next = place + direction * forward;
        if (place.y * next.y < 0)
        {
            const float3 crossing = lerp(place, next, place.y / (place.y - next.y));
            const float4 disk = DiskAt(crossing, normalize(direction));
            color += disk.rgb * open;
            if (seen == 0 && disk.a > 0.15)
            {
                seen = passed + forward * 0.5;
            }
            open *= 1 - disk.a;
        }
        // Beams out of the poles.
        const float wide = 0.05 + 0.02 * abs(place.y);
        const float beam = exp(-dot(place.xz, place.xz) / (wide * abs(place.y) + 0.02)) * exp(-abs(place.y) * 0.16) * smoothstep(0.8, 1.6, abs(place.y));
        const float waves = 0.5 + 0.8 * SoundAt(saturate(abs(place.y) * 0.08), abs(place.y) * 0.05);
        color += lerp(PaletteAt(Source[3].w + 0.5), Palette[4].rgb, 0.4) * beam * forward * open * Source[3].x * waves * 1.6;
        place = next;
        passed += forward;
    }
    if (!isCaught)
    {
        color += SpaceAt(normalize(direction), 0.5 + 0.5 * Source[3].z, Source[3].w, Source[0].x) * open;
    }
    // Light that has circled the hole.
    color += lerp(PaletteAt(Source[3].w + 0.1), Palette[4].rgb, 0.5) * exp(-pow((closest - 1.53) * 16, 2)) * (0.25 + 1.2 * Source[2].w) * open;
    Fresh[id.xy] = float4(Sound(color), 1);

    // As if the light had come straight, which is right everywhere but close to the hole.
    const Camera before = CameraFrom(Source[1]);
    const float3 way = camera.place + start * (seen > 0 ? seen : 200) - before.place;
    const float depth = max(dot(way, before.forward), 0.05);
    const float2 screenBefore = float2(dot(way, before.right), -dot(way, before.up)) / depth;
    const float2 moved = uv - FromCenter(screenBefore / (2 * Widening));
    // The first step has nothing before it.
    Motion[id.xy] = Source[1].w > 0 ? clamp(moved, -0.05, 0.05) * StepShare : 0;
}
