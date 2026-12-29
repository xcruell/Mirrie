// Disturbance: decides where the picture tears, and where the torn pieces drift. They look like wet paint that slides
// along with a movement that no longer belongs to it. Everything is soft, so that no grid ever shows.
#include "Noise.hlsli"

Texture2D<float2> Motion : register(t2);
// The drift in xy, and in z how much of the picture hangs.
Texture2D<float4> TearsBefore : register(t3);
RWTexture2D<float4> Tears : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 count;
    Tears.GetDimensions(count.x, count.y);
    const float2 uv = (id.xy + 0.5) / count;
    // Pieces with winding edges that slowly change.
    float2 place = ToCenter(uv) / TearSize;
    place += 0.9 * NoiseAt(float3(place * 0.45, Time * 0.11)).xy;
    const float shape = Clouds(float3(place * float2(0.8, 0.5), Time * 0.17), 3).x;
    const float wanted = TearShare > 0 ? smoothstep(-0.07, 0.07, shape - lerp(0.45, -0.15, TearShare)) : 0;
    const float4 before = TearsBefore[id.xy];
    const float hanging = lerp(before.z, wanted, wanted > before.z ? 0.25 : saturate(TearRepair * 2));
    // Keeps its way for a while, whatever the picture below does.
    const float2 drift = lerp(before.xy, Motion.SampleLevel(Smooth, uv, 0) * TearForce, lerp(0.5, 0.05, hanging));
    Tears[id.xy] = float4(drift, hanging, 0);
}
