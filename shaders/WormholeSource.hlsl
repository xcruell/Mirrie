// Source: a flight through an endless tunnel. See WormholeRules for the values.
#include "Colors.hlsli"
#include "Music.hlsli"
#include "Noise.hlsli"

RWTexture2D<float4> Fresh : register(u0);
RWTexture2D<float2> Motion : register(u1);

static const float Sight = 34;
static const float Widening = 1.05;

struct Section
{
    float folds;
    float foldDepth;
    float twist;
    float ribs;
    float patternScale;
    float patternWarp;
    float color;
    float veins;
    // 0 for rock, 1 for a glowing net, 2 for winding bands, 3 for scales.
    float material;
    float corners;
};

Section SectionAt(uint place)
{
    const float4 shape = Source[place];
    const float4 pattern = Source[place + 1];
    const float2 kind = place == 2 ? Source[9].xy : Source[9].zw;
    const Section section = {shape.x, shape.y, shape.z, shape.w, pattern.x, pattern.y, pattern.z, pattern.w, kind.x, kind.y};
    return section;
}

// How much of the next section there is at this depth.
float ShareOfNext(float depth)
{
    return smoothstep(-2.5, 2.5, depth - Source[6].x);
}

// The middle of the tunnel winds through space.
float2 Center(float depth)
{
    const float bend = Source[1].x;
    const float place = depth + Source[1].y;
    return bend * float2(sin(place * 0.13) + 0.45 * sin(place * 0.29 + 1.3), cos(place * 0.107) + 0.4 * sin(place * 0.23));
}

float RadiusOf(Section section, float angle, float depth)
{
    const float fold = cos(section.folds * angle + section.twist * depth * section.folds * 0.35);
    const float rib = pow(0.5 + 0.5 * cos(depth * 2.1), 6);
    // From a circle to as many flat sides as there are folds, which turn along the way.
    const float sides = section.folds + 1;
    const float side = 6.28318 / sides;
    const float turned = angle + section.twist * depth * 0.5;
    const float flat = cos(side / 2) / cos((frac(turned / side) - 0.5) * side);
    return lerp(1, flat * 1.12, section.corners) + section.foldDepth * fold * (1 - 0.7 * section.corners) - section.ribs * rib;
}

// The shocks that run along the walls push them outward.
float ShockAt(float distance)
{
    const float4 off = distance - Source[7];
    return dot(exp(-off * off * 0.35), Source[8]);
}

float WallRadius(float3 place, float2 fromCenter, float distance)
{
    const float angle = atan2(fromCenter.y, fromCenter.x);
    const float share = ShareOfNext(place.z);
    float radius = 0;
    // Nearly always there is only one section, which halves the work.
    [branch] if (share < 1)
    {
        radius += (1 - share) * RadiusOf(SectionAt(2), angle, place.z);
    }
    [branch] if (share > 0)
    {
        radius += share * RadiusOf(SectionAt(4), angle, place.z);
    }
    // At the border, the wall is torn open.
    const float border = place.z - Source[6].x;
    radius += (0.5 + 1.6 * Source[1].w) * exp(-border * border * 0.5);
    radius += 0.3 * NoiseAt(float3(place.xy * 0.7, place.z * 0.45)).x;
    // Rock, coral or folded cloth: a relief that catches the light.
    const float4 relief = NoiseAt(float3(fromCenter * 1.9, place.z * 1.25) * lerp(Source[3].x, Source[5].x, share));
    radius += 0.17 * abs(relief.y) + 0.1 * relief.z;
    return radius * Source[1].z + 0.22 * ShockAt(distance);
}

// How far the wall is away, negative beyond it. distance is the way from the viewer.
float Room(float3 place, float distance)
{
    const float2 fromCenter = place.xy - Center(place.z);
    return WallRadius(place, fromCenter, distance) - length(fromCenter);
}

struct Camera
{
    float3 place;
    float3 right;
    float3 up;
    float3 forward;
};

Camera CameraAt(float travel, float roll)
{
    Camera camera;
    camera.place = float3(Center(travel), travel);
    const float ahead = travel + 3.2;
    camera.forward = normalize(float3(Center(ahead), ahead) - camera.place);
    float sine;
    float cosine;
    sincos(roll, sine, cosine);
    const float3 right = normalize(cross(float3(sine, cosine, 0), camera.forward));
    camera.right = right;
    camera.up = cross(camera.forward, right);
    return camera;
}

// The pattern of the wall: clouds that are bent by clouds. x is the color, y the bright veins.
float2 Pattern(Section section, float3 fromCenter)
{
    const float3 place = float3(fromCenter.xy * 2.2, fromCenter.z * 1.1) * section.patternScale;
    const float3 bent = place + section.patternWarp * Clouds(place * 0.8 + float3(0, 0, Source[6].y * 0.05), 3).xyz;
    const float4 clouds = Clouds(bent + 3.1, 4);
    const float veins = pow(saturate(1 - abs(clouds.y * 1.7)), 22 - 12 * section.veins);
    const float around = atan2(fromCenter.y, fromCenter.x) / 6.28318;
    float lines = veins;
    float tint = clouds.x * 0.5;
    if (section.material == 1)
    {
        // A net that is bent a little, with knots that shine.
        const float2 cell = float2(around * (section.folds + 3) * 3, fromCenter.z * 0.9) + 0.35 * clouds.xy;
        const float2 off = abs(frac(cell) - 0.5);
        lines = 0.2 * veins + pow(saturate(1.02 - 2 * min(off.x, off.y)), 26) + 1.5 * exp(-dot(off, off) * 60);
        tint = 0.25 * Hash(uint3((int2)floor(cell + 0.5) + 4096, 3)).x + 0.2 * clouds.x;
    }
    else if (section.material == 2)
    {
        // Bands that wind around the tunnel like on a shell.
        const float band = frac(around * (section.folds + 1) + fromCenter.z * 0.16 * sign(section.twist) + 0.12 * clouds.x);
        lines = 0.4 * veins + pow(saturate(1 - abs(band - 0.5) * 2.6), 5);
        tint = floor(band * 4) * 0.12 + 0.15 * clouds.x;
    }
    else if (section.material == 3)
    {
        // Scales that overlap like on a snake.
        float2 cell = float2(around * (section.folds + 4) * 4, fromCenter.z * 1.5) + 0.12 * clouds.xy;
        cell.x += 0.5 * (floor(cell.y) % 2);
        const float2 off = frac(cell) - float2(0.5, 0);
        const float edge = length(off * float2(1, 0.9));
        lines = 0.25 * veins + pow(saturate(1 - abs(edge - 0.62) * 5), 4);
        tint = 0.3 * edge + 0.2 * Hash(uint3((int2)floor(cell) + 4096, 9)).x;
    }
    return float2(section.color + tint + fromCenter.z * 0.02, lines);
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / Size;
    const float2 screen = ToCenter(uv) * 2 * Widening;
    const Camera camera = CameraAt(Source[0].x, Source[0].z);
    const float3 direction = normalize(camera.forward + camera.right * screen.x - camera.up * screen.y);

    // Beams that wind around the way, collected along the ray.
    float3 beams = 0;
    float beamDistance = 0;
    float distance = 0.15;
    float room = 0;
    for (int stride = 0; stride < 64 && distance < Sight; ++stride)
    {
        const float3 place = camera.place + direction * distance;
        room = Room(place, distance);
        if (room < 0.002 * distance)
        {
            break;
        }
        const float forward = max(room * 0.62, 0.02 + distance * 0.004);
        for (int beam = 0; beam < 2; ++beam)
        {
            const float turn = place.z * 0.33 + beam * 3.1416 + Source[6].y * 0.6 + sin(place.z * 0.21 + beam);
            const float2 middle = Center(place.z) + 0.6 * float2(cos(turn), sin(turn));
            const float off = length(place.xy - middle);
            const float sound = SoundAt(0.25 + beam * 0.5, distance * 0.035);
            const float3 light = PaletteAt(0.5 + beam * 0.25 + place.z * 0.01) * sound * sound * forward * 0.006 / (0.002 + off * off);
            beams += light;
            beamDistance += Luminance(light) * distance;
        }
        distance += forward;
    }

    const float3 place = camera.place + direction * distance;
    const float2 fromCenter = place.xy - Center(place.z);
    // The slope of the wall, from its four neighbors.
    const float reach = 0.012 * (1 + distance * 0.3);
    const float2 corner = float2(1, -1);
    float3 normal = normalize(corner.xyy * Room(place + corner.xyy * reach, distance) +
                                    corner.yyx * Room(place + corner.yyx * reach, distance) +
                                    corner.yxy * Room(place + corner.yxy * reach, distance) +
                                    corner.xxx * Room(place + corner.xxx * reach, distance));

    const float share = ShareOfNext(place.z);
    const float3 wall = float3(fromCenter, place.z);
    // Fine grain that only shows nearby.
    normal = normalize(normal + 0.75 * exp(-distance * 0.14) * Clouds(wall * 3.4, 3).xyz);
    // Hollows get less light.
    const float open = saturate(Room(place + normal * 0.3, distance) / 0.3);
    float2 pattern = 0;
    [branch] if (share < 1)
    {
        pattern += (1 - share) * Pattern(SectionAt(2), wall);
    }
    [branch] if (share > 0)
    {
        pattern += share * Pattern(SectionAt(4), wall);
    }

    // Low tones shine at the bottom, high ones at the top, and what is heard runs away into the depth.
    const float around = abs(atan2(fromCenter.x, -fromCenter.y)) / 3.1416;
    const float sound = SoundAt(around, distance * 0.03);
    const float shock = ShockAt(distance);
    const float facing = saturate(dot(normal, -direction));

    // Crevices glow across the wall, each in its own color and with its own tone. They light the relief.
    const float gap = 4.2;
    const float bentDepth = place.z + 1.5 * NoiseAt(wall * float3(0.8, 0.8, 0.3) + 5).w;
    const float number = floor(bentDepth / gap);
    const float off = bentDepth - (number + 0.5) * gap;
    const float tone = Hash(uint3((uint)(int)number, 3, 7)).x;
    const float crevice = 0.12 + 1.5 * pow(SoundAt(tone * 0.9, distance * 0.03), 2) + 1.4 * shock;
    const float3 creviceColor = PaletteAt(0.3 + tone * 0.6);
    const float3 toCrevice = float3(-normalize(fromCenter + 1e-4) * 0.35, -sign(off));
    const float lit = saturate(dot(normal, normalize(toCrevice)) * 0.7 + 0.3) * exp(-abs(off) * 0.75);

    const float3 base = PaletteAt(pattern.x);
    // Dark rock, colored where the light touches it.
    float3 color = base * (0.015 + 0.1 * facing * (0.3 + sound));
    color += (base * 0.6 + 0.15) * creviceColor * lit * crevice * 1.7;
    color += creviceColor * exp(-off * off * 90) * crevice * 2.6;
    color *= 0.25 + 0.75 * open;
    // Wet rock mirrors the light from the end of the tunnel and from the crevices.
    const float3 mirrored = reflect(direction, normal);
    const float3 ahead = normalize(float3(Center(place.z + 7), place.z + 7) - place);
    const float gloss = pow(saturate(dot(mirrored, ahead)), 18) + 1.4 * pow(saturate(dot(mirrored, normalize(toCrevice))), 26);
    color += lerp(creviceColor, Palette[4].rgb, 0.12) * gloss * open * (0.05 + 0.35 * sound + 0.22 * crevice);
    // A thin film that shimmers where one looks along the wall, like on a soap bubble.
    const float rim = pow(1 - facing, 4);
    color += PaletteAt(pattern.x + 0.4 + facing) * rim * (0.04 + 0.5 * sound);
    color += base * pattern.y * (0.06 + 2.2 * sound * sound + 1.1 * shock);
    // Sparks with the high tones.
    const float spark = pow(saturate(NoiseAt(wall * float3(11, 11, 8)).z), 6);
    color += Palette[4].rgb * spark * 22 * Source[6].z;
    const float border = place.z - Source[6].x;
    color += lerp(creviceColor, Palette[4].rgb, 0.3) * exp(-border * border * 2.5) * (0.3 + 1.6 * Source[1].w);

    // The light at the end gets stronger until the drop.
    const float fog = 1 - exp(-distance * distance * 0.0045);
    const float3 end = lerp(PaletteAt(0.5 + Source[6].y * 0.01), Palette[4].rgb, 0.12) * (0.05 + 0.9 * Source[6].w + 0.3 * Source[1].w);
    color = lerp(color, end, fog);
    const float beamLight = Luminance(beams);
    const float beamShare = beamLight / (beamLight + Luminance(color) + 0.001);
    color += beams;

    Fresh[id.xy] = float4(Sound(color), 1);

    // Where this piece of wall was a step ago, or the beam in front of it if that is what one sees.
    const float seen = lerp(distance, beamDistance / max(beamLight, 1e-6), smoothstep(0.3, 0.7, beamShare));
    const Camera before = CameraAt(Source[0].y, Source[0].w);
    const float3 way = camera.place + direction * seen - before.place;
    const float depth = max(dot(way, before.forward), 0.05);
    const float2 screenBefore = float2(dot(way, before.right), -dot(way, before.up)) / depth;
    Motion[id.xy] = clamp(uv - FromCenter(screenBefore / (2 * Widening)), -0.2, 0.2);
}
