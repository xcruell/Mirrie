// Source: large shapes like ink or liquid metal, filmed by a restless camera. See LiquidCrystalRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

// x is the height of the liquid, yz how it was bent.
float3 Liquid(float2 place)
{
    const float time = Source[3].x * 0.16;
    const float3 seeded = float3(place, Source[2].x + time);
    const float3 first = Clouds(seeded, 2).xyz;
    const float3 second = Clouds(seeded + Source[2].z * 1.6 * float3(first.xy, 0) + 4.2, 2).xyz;
    const float value = Clouds(seeded + Source[2].z * 1.9 * float3(second.xy, first.z * 0.3) + 8.5, 3).x;
    // From round drops to sharp folds.
    const float folded = 0.5 - abs(value * 1.8);
    return float3(lerp(value, folded, Source[2].w), second.xy);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv);
    float sine;
    float cosine;
    sincos(Source[0].w, sine, cosine);
    const float2x2 turned = {cosine, -sine, sine, cosine};
    const float scale = Source[2].y * 2.6;
    const float2 place = (mul(turned, screen) * Source[0].z + Source[0].xy) * scale;

    const float3 liquid = Liquid(place);
    const float reach = 0.012;
    const float2 slope = float2(Liquid(place + float2(reach, 0)).x, Liquid(place + float2(0, reach)).x) - liquid.x;
    const float3 normal = normalize(float3(-slope / reach * 0.55, 1));

    const float sound = SoundAt(saturate(0.5 + liquid.y * 0.8), length(screen) * 0.35);
    const float3 light = normalize(float3(-0.5, -0.65, 0.6));
    const float diffuse = saturate(dot(normal, light));
    const float3 mirrored = reflect(float3(0, 0, -1), normal);
    const float shine = pow(saturate(dot(mirrored, light)), 40);
    const float rim = pow(1 - normal.z, 1.6);

    const float layer = liquid.x * 0.9 + liquid.z * 0.35 + 0.1 * Source[3].x * 0.1;
    float3 color = PaletteAt(layer) * (0.02 + 0.6 * diffuse * diffuse) * (0.3 + 1.1 * sound);
    // The surroundings mirror in it.
    color += PaletteAt(layer + 0.45 + mirrored.y * 0.35) * rim * (0.15 + 0.7 * sound);
    color += Palette[4].rgb * shine * (0.3 + 1.2 * Source[3].z);
    // Glowing edges where two layers meet.
    const float edge = pow(saturate(1 - abs(liquid.x) * 9), 3);
    color += lerp(PaletteAt(layer + 0.5), Palette[4].rgb, 0.12) * edge * (0.12 + 1.9 * sound * sound + 1.2 * Source[3].y);

    Fresh[id.xy] = float4(Sound(color), 1);

    // The camera moves over the liquid, and the liquid flows by itself.
    const float turn = Source[1].w;
    const float2 camera = Source[1].z * screen + turn * float2(screen.y, -screen.x) - mul(Source[1].xy, turned);
    const float2 flow = Current(place * 0.8 + Source[2].x, Source[3].x * 0.2) * Source[4].x;
    Motion[id.xy] = (camera + flow) / float2(Aspect(), 1);
}
