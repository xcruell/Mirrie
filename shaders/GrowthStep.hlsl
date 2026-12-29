// Growth: two substances that feed on each other and form cells, corals and worms. After P. Gray and S. Scott, 1984, with
// the laplacian of K. Sims. x feeds y. z is how long something has been alive here, w how fast it grows right now.
#include "Noise.hlsli"

Texture2D<float4> Before : register(t1);
Texture2D<float4> LeftOver : register(t2);
RWTexture2D<float4> Growing : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Growing.GetDimensions(size.x, size.y);
    const float2 uv = (id.xy + 0.5) / size;
    const float2 screen = ToCenter(uv);
    const float2 texel = 1 / size;
    const float4 old = LeftOver.SampleLevel(Smooth, uv, 0);
    if (old.a > 0)
    {
        // Grows out of whatever was bright in the last picture.
        const float light = dot(old.rgb, 0.33);
        const float alive = smoothstep(0.1, 0.35, light + 0.25 * NoiseAt(float3(screen * 14, Source[0].y)).x);
        Growing[id.xy] = float4(1 - 0.5 * alive, 0.27 * alive, alive * 0.5, 0);
        return;
    }
    // The whole colony slowly drifts, turns and comes closer. Only once for each step.
    const float2 way = Source[1].x * screen + Source[1].y * float2(screen.y, -screen.x) + Source[1].z * Current(screen * 1.6 + Source[0].y, Source[0].x * 0.05);
    const float2 origin = uv - way / float2(Aspect(), 1) * Source[1].w;
    const float4 center = Before.SampleLevel(Smooth, origin, 0);
    // Along the currents they spread farther than across, which draws them out into veins and stripes.
    const float2 current = Current(screen * 0.8 + Source[0].y + 11, Source[0].x * 0.02);
    const float2 along = current / (length(current) + 1e-4);
    const float2 grain = lerp(1, along * along * 2, Source[3].y);
    const float slant = Source[3].y * along.x * along.y;
    const float2 reach = texel * Source[3].z;
    float2 around = 0;
    float2 corners = 0;
    for (int side = -1; side <= 1; side += 2)
    {
        around += Before.SampleLevel(Smooth, origin + float2(side, 0) * reach, 0).xy * grain.x;
        around += Before.SampleLevel(Smooth, origin + float2(0, side) * reach, 0).xy * grain.y;
        corners += Before.SampleLevel(Smooth, origin + float2(side, side) * reach, 0).xy * (1 + 2 * slant);
        corners += Before.SampleLevel(Smooth, origin + float2(side, -side) * reach, 0).xy * (1 - 2 * slant);
    }
    const float2 spread = 0.2 * around + 0.05 * corners - center.xy;

    // Different rules at different places, so that several kinds live side by side.
    const float4 region = NoiseAt(float3(screen * 0.9 + Source[0].y, Source[0].x * 0.03));
    const float feed = Source[2].x + Source[2].z * region.x;
    const float kill = Source[2].y + Source[2].w * region.y;
    const float reaction = center.x * center.y * center.y;
    const float2 change = float2(Source[3].x * spread.x - reaction + feed * (1 - center.x), Source[3].x * 0.5 * spread.y + reaction - (feed + kill) * center.y);
    float2 next = saturate(center.xy + change);

    // Strokes tear holes and plant something new beside them.
    for (int seed = 0; seed < 4; ++seed)
    {
        const float4 values = Source[4 + seed];
        const float2 off = screen - values.xy;
        const float distance = length(off) + 0.3 * values.z * NoiseAt(float3(off / (0.05 + values.z) * 1.3 + seed * 5, seed * 3)).x + 0.02 * NoiseAt(float3(screen * 13, seed)).y;
        const float ring = exp(-pow((distance - values.z) * 34, 2)) * values.w;
        next.y = lerp(next.y, 0.32, saturate(ring));
        next.x = lerp(next.x, 0.5, saturate(ring));
        const float inside = saturate((values.z - 0.035 - distance) * 26) * values.w;
        next = lerp(next, float2(1, 0), saturate(inside * 0.5));
    }
    // Never dies out completely.
    const float spore = smoothstep(0.62, 0.7, NoiseAt(float3(screen * 11, Source[0].x * 0.4)).z);
    next.y = max(next.y, spore * 0.2 * step(center.y, 0.02));

    const float growth = (next.y - center.y) * 40;
    Growing[id.xy] = float4(next, lerp(center.z, saturate(next.y * 3), 0.0025), lerp(center.w, growth, 0.12));
}
