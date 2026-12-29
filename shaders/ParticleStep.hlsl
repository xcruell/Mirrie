// Particles: dust and sparks that the movement of the picture carries along, no matter which style makes it.
#include "Noise.hlsli"
#include "Particles.hlsli"

Texture2D<float2> Motion : register(t1);
RWStructuredBuffer<Particle> Particles : register(u0);

Particle Begin(uint number, bool isFirst)
{
    const float3 chance = Hash(uint3(number, Step, 17));
    const float3 more = Hash(uint3(number, Step, 91));
    Particle particle;
    particle.place = chance.xy;
    particle.way = 0;
    particle.life = lerp(50, 260, chance.z);
    // At the start, not all of them at once.
    particle.age = isFirst ? more.z * particle.life : 0;
    particle.kind = more.x;
    particle.depth = more.y;
    return particle;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const uint number = id.y * ParticleGrid.x + id.x;
    Particle particle = Particles[number];
    const bool isInside = all(particle.place > -0.05) && all(particle.place < 1.05);
    if (particle.age >= particle.life || !isInside)
    {
        particle = Begin(number, particle.life == 0);
    }
    // The near ones pass by faster than what is behind them.
    const float2 carried = Motion.SampleLevel(Smooth, particle.place, 0) * ParticlePull * (0.8 + 1.3 * particle.depth);
    const float2 screen = ToCenter(particle.place);
    const float2 drift = ParticleDrift * Current(screen * 2.3 + particle.depth * 5, Time * 0.21) / float2(Aspect(), 1);
    particle.way = lerp(particle.way, carried + drift, 0.12);
    particle.place += particle.way;
    particle.age += 1;
    Particles[number] = particle;
}
