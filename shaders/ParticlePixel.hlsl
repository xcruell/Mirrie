// Particles: a bright core with a halo, added to the light of the picture.
float4 main(float4 position : SV_Position, float2 across : ACROSS, float3 light : LIGHT) : SV_Target
{
    const float off = dot(across, across);
    const float shine = saturate(1 - off);
    return float4(light * (0.18 * shine * shine + 2.4 * shine * exp(-off * 16)), 0);
}
