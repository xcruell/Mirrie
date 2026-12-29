// Source: curtains of light high above, seen from below. See AuroraRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float Widening = 0.62;

struct Curtain
{
    float light;
    // From 0 to 1, along the folds. Decides about the tone it follows and its color.
    float tone;
};

// How much light hangs above this place. It is the same at every height, which makes it look like cloth.
Curtain CurtainAt(float2 place)
{
    const float time = Source[2].x;
    const float2 wide = place * Source[2].w;
    const float4 folds = NoiseAt(float3(wide * 0.55 + Source[6].w, time * 0.05));
    const float2 bent = wide + Source[2].z * folds.xy;
    const float4 sheet = NoiseAt(float3(bent * float2(0.9, 0.62), time * 0.09 + 7));
    // Where the noise passes zero there is a long, winding line.
    const float sharpness = Source[3].w;
    const float first = exp(-sheet.x * sheet.x * sharpness);
    const float second = 0.55 * exp(-sheet.y * sheet.y * sharpness * 1.8);
    // Fine rays stand side by side along the cloth.
    const float4 fine = NoiseAt(float3(bent * 6.5, time * 0.35));
    const float rays = lerp(1, saturate(0.55 + 0.95 * fine.x + 0.5 * fine.y), Source[3].x);
    // Brighter waves run along it with the strokes.
    const float along = frac(folds.z * 0.5 + 0.5 + 0.12 * bent.x);
    const float4 off = abs(frac(along - Source[4] + 0.5) - 0.5);
    const float surge = dot(exp(-off * off * 60), Source[5]);
    Curtain curtain;
    curtain.tone = saturate(0.5 + 0.75 * folds.w + 0.2 * fine.z);
    curtain.light = (first + second) * rays * (1 + 2.2 * surge);
    return curtain;
}

struct Camera
{
    float2 place;
    float3 right;
    float3 up;
    float3 forward;
};

Camera CameraFrom(float4 values)
{
    Camera camera;
    camera.place = values.xy;
    float2 tilt;
    sincos(values.z, tilt.x, tilt.y);
    float2 roll;
    sincos(values.w, roll.x, roll.y);
    camera.forward = float3(0, tilt.x, tilt.y);
    const float3 right = float3(1, 0, 0);
    const float3 up = float3(0, tilt.y, -tilt.x);
    camera.right = right * roll.y + up * roll.x;
    camera.up = up * roll.y - right * roll.x;
    return camera;
}

float3 Star(float2 place, float time)
{
    const float2 cell = floor(place);
    const float3 chance = Hash(uint3((int2)cell + 4096, 5));
    const float off = length(place - cell - 0.2 - 0.6 * chance.xy);
    const float twinkle = 0.7 + 0.3 * sin(time * (2 + 5 * chance.z) + chance.x * 40);
    return pow(chance.z, 9) * exp(-off * off * 500) * twinkle;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv) * 2 * Widening;
    const Camera camera = CameraFrom(Source[0]);
    const float3 direction = normalize(camera.forward + camera.right * screen.x - camera.up * screen.y);
    const float rising = max(direction.y, 0.03);

    static const int Layers = 40;
    // Another offset for each pixel and step. The feedback turns that into smooth light.
    const float offset = frac(52.9829189 * frac(dot(id.xy + 5.588238 * (Step % 64), float2(0.06711056, 0.00583715))));
    float3 light = 0;
    float weights = 1e-4;
    float distances = 0;
    for (int layer = 0; layer < Layers; ++layer)
    {
        const float height = pow((layer + offset) / Layers, 1.5);
        const float distance = (1 + height * Source[3].y) / rising;
        const float2 place = camera.place + direction.xz * distance;
        const Curtain curtain = CurtainAt(place);
        const float sound = SoundAt(curtain.tone, height * 0.35);
        // A sharp lower edge, and light that fades upward. Loud tones reach higher.
        const float reach = 4.2 - 2.6 * sound;
        const float fade = smoothstep(0, 0.035, height) * exp(-height * reach);
        const float edge = exp(-height * height * 1500) * Source[3].z;
        const float far = exp(-distance * 0.13);
        const float strength = curtain.light * far * (0.25 + Source[6].y * sound);
        const float3 color = PaletteAt(Source[6].x + 0.25 + 0.5 * height + 0.22 * curtain.tone);
        const float3 low = lerp(PaletteAt(Source[6].x + 0.05), Palette[4].rgb, 0.08);
        const float3 added = (color * fade + low * edge) * strength;
        light += added;
        const float weight = Luminance(added);
        weights += weight;
        distances += weight * distance;
    }
    light *= 6.0 / Layers;

    // The dark behind has a color as well, and a veil that breathes.
    const float2 sky = camera.place * 0.05 + direction.xz / rising * 0.25;
    const float veil = 0.5 + 0.9 * Clouds(float3(sky, Source[2].x * 0.03), 3).x;
    float3 color = Palette[0].rgb * (0.25 + 0.9 * veil * Source[6].z) + PaletteAt(Source[6].x + 0.6) * 0.035 * veil * Source[6].z;
    const float3 stars = Star(direction.xz / (0.4 + rising) * 26, Source[2].x) + Star(direction.xz / (0.4 + rising) * 47 + 9, Source[2].x);
    color += Palette[4].rgb * stars * 1.6 / (1 + 6 * Luminance(light));
    if (Source[8].x < 1)
    {
        // A shooting star, whose tail follows it.
        const float2 way = Source[7].zw;
        const float2 off = ToCenter(uv) - Source[7].xy - way * Source[8].x;
        const float behind = dot(off, -normalize(way));
        const float beside = length(off + normalize(way) * behind);
        const float tail = exp(-max(behind, 0) * 14) * step(-0.004, behind);
        color += Palette[4].rgb * exp(-beside * beside * 90000) * tail * 5 * sin(Source[8].x * 3.1416);
    }
    color += light;
    Fresh[id.xy] = float4(Sound(color), 1);

    const float seen = distances / weights + 1e-3;
    const Camera before = CameraFrom(Source[1]);
    const float2 ground = camera.place - before.place;
    const float3 way = direction * max(seen, 1) + float3(ground.x, 0, ground.y);
    const float depth = max(dot(way, before.forward), 0.05);
    const float2 screenBefore = float2(dot(way, before.right), -dot(way, before.up)) / depth;
    Motion[id.xy] = clamp(uv - FromCenter(screenBefore / (2 * Widening)), -0.1, 0.1);
}
