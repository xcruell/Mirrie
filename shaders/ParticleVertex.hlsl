// Particles: a small area for each, longer the faster it moves.
#include "Colors.hlsli"
#include "Particles.hlsli"

StructuredBuffer<Particle> Particles : register(t0);

struct Corner
{
    float4 position : SV_Position;
    // From -1 to 1 across the particle.
    float2 across : ACROSS;
    float3 light : LIGHT;
};

Corner main(uint vertex : SV_VertexID, uint number : SV_InstanceID)
{
    const Particle particle = Particles[number];
    Corner corner;
    corner.across = float2(vertex & 1 ? 1 : -1, vertex & 2 ? 1 : -1);
    // Few are large and soft, as if they were close to the lens.
    const float large = pow(saturate(particle.kind), 14);
    const float size = 2.4 * ParticleSize * (0.35 + 0.9 * particle.depth + 7 * large);
    const float2 way = particle.way * float2(Aspect(), 1);
    const float speed = length(way);
    const float2 along = speed > 1e-6 ? way / speed : float2(1, 0);
    const float2 aside = float2(-along.y, along.x);
    const float stretched = size + min(speed * 2.2, 0.12);
    const float2 screen = ToCenter(particle.place - particle.way * (1 - StepShare)) + along * corner.across.x * stretched + aside * corner.across.y * size;
    const float2 uv = FromCenter(screen);

    // Not all of them exist at the same time.
    const float isThere = saturate((ParticleShare - frac(particle.kind * 97.31 + particle.depth * 13.7)) * 20);
    const float fading = sin(3.14159 * saturate(particle.age / max(particle.life, 1)));
    const float glitter = 0.65 + 0.35 * sin(particle.age * (0.1 + 0.35 * particle.depth) + particle.kind * 40);
    // The light of a particle spreads over its area.
    const float strength = ParticleLight * isThere * fading * glitter * 2.2 * sqrt(size / stretched) / (1 + 26 * large);
    corner.light = lerp(PaletteAt(0.25 + particle.kind * 0.75), Palette[4].rgb, 0.15) * strength;
    corner.position = strength > 0.0005 ? float4(uv.x * 2 - 1, 1 - uv.y * 2, 0, 1) : float4(-2, -2, 0, 1);
    return corner;
}
