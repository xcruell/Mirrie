// Source: images, filmed by a moving camera, as a video without key pictures: after a cut, only their movement gets
// through. The feedback drags the old image along with it. See DatamoshRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

Texture2DArray<float4> Images : register(t3);
RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

// Which part of an image the place in the picture shows. Fills the picture without distorting the image.
float2 OnImage(float2 uv, float2 size)
{
    const float2 place = (uv - 0.5) * Source[1].z + Source[1].xy;
    const float shape = Aspect() / (size.x / size.y);
    return 0.5 + place * (shape > 1 ? float2(1, 1 / shape) : float2(shape, 1));
}

// Without any image: strange fruit, spheres in front of a bright sky, different for every number.
float3 InventedAt(float2 uv, float blur)
{
    const float2 place = (uv - 0.5) * float2(1.78, 1);
    const float3 chance = Hash(uint3((uint)Source[0].x, 3, 8));
    const float4 clouds = Clouds(float3(place * 1.8 + chance.xy * 9, chance.z * 5), 4);
    float3 color = lerp(PaletteAt(chance.x + 0.1), PaletteAt(chance.x + 0.4), saturate(uv.y + 0.5 * clouds.x)) * (0.35 + 0.5 * uv.y);
    color += Palette[4].rgb * pow(saturate(0.4 + clouds.y), 3) * 0.5;
    for (int ball = 0; ball < 7; ++ball)
    {
        const float3 where = Hash(uint3((uint)Source[0].x, ball, 17));
        const float radius = 0.08 + 0.2 * where.z;
        const float2 off = (place - (where.xy - 0.5) * float2(1.7, 0.95)) / radius;
        const float away = length(off);
        const float3 normal = float3(off, sqrt(saturate(1 - away * away)));
        const float light = saturate(dot(normal, normalize(float3(-0.5, -0.6, 0.6))));
        const float stripes = 0.6 + 0.4 * sin(dot(off, float2(3, 7) * where.x) * 5 + 6 * clouds.z);
        const float3 fruit = PaletteAt(where.x + 0.25 * stripes) * (0.06 + 0.9 * light) * stripes + Palette[4].rgb * pow(light, 24);
        color = lerp(color, fruit, smoothstep(1 + blur, 1 - 0.02 - blur, away));
    }
    return color;
}

float3 ImageAt(float2 uv, float level)
{
    float width;
    float height;
    float count;
    float levels;
    Images.GetDimensions(0, width, height, count, levels);
    float3 color = 0;
    [branch] if (count < 1)
    {
        color = InventedAt(OnImage(uv, float2(1.78, 1)), level * 0.05);
    }
    else
    {
        const float number = (uint)Source[0].x % max((uint)count, 1);
        color = Images.SampleLevel(Smooth, float3(OnImage(uv, float2(width, height)), number), level).rgb;
    }
    return color;
}

// Large shapes in front move farther than what lies behind them.
float DepthAt(float2 uv)
{
    return saturate(0.25 + 1.1 * sqrt(Luminance(ImageAt(uv, 5))));
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    const float mosh = Source[0].z;
    float3 image = ImageAt(uv, 0);
    const float sound = SoundAt(saturate(Luminance(image)), 0.05);
    image *= 0.75 + 0.45 * sound * Source[3].y;
    image += Palette[4].rgb * pow(Luminance(image), 2) * 0.4 * Source[3].z;

    // A video knows the movement only for small blocks. Their borders are soft and lie unevenly, so that they show as a
    // grain in what flows, and not as squares.
    const float grid = Source[0].w;
    const float2 bent = screen + 0.35 * grid * NoiseAt(float3(screen * 21, 3)).xy;
    const float2 cell = floor(bent / grid) + 0.5;
    const float2 within = bent / grid - cell;
    const float2 block = lerp(bent, cell * grid, smoothstep(0.62, 0.36, max(abs(within.x), abs(within.y))));
    const float2 place = lerp(screen, block, 0.85 * saturate(mosh * 1.6));
    const float2 at = saturate(FromCenter(place));
    const float depth = DepthAt(at);
    const float reach = 0.03;
    const float2 slope = float2(DepthAt(at + float2(reach / Aspect(), 0)) - DepthAt(at - float2(reach / Aspect(), 0)), DepthAt(at + float2(0, reach)) - DepthAt(at - float2(0, reach))) / (2 * reach);
    const float2 camera = Source[2].z * place - Source[2].xy * float2(Aspect(), 1) + Source[2].w * float2(place.y, -place.x);
    // Shapes bulge out and turn around themselves, which is how one recognizes them although their colors are missing.
    const float2 shape = Source[1].w * (float2(slope.y, -slope.x) * 0.7 - slope * 0.5) * mosh;
    const float2 way = camera * lerp(1, depth * 2 * Source[3].x, saturate(mosh * 2)) + shape;

    // The image comes back in patches, first where it has edges.
    const float edge = saturate(4 * length(image - ImageAt(uv, 3)));
    const float patches = 0.5 + 0.85 * NoiseAt(float3(place * 5, Source[0].x)).x + 0.25 * edge;
    const float back = smoothstep(0.12, -0.12, mosh * 1.35 - 0.2 - patches);
    Fresh[id.xy] = float4(Sound(image), mosh > 0 ? max(back, 0.05 * edge * (1 - mosh)) : 1);
    Motion[id.xy] = clamp(way / float2(Aspect(), 1), -0.05, 0.05) * StepShare;
}
