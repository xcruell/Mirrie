#ifndef PARTICLES_HLSLI
#define PARTICLES_HLSLI

struct Particle
{
    // In the picture, from 0 to 1, and the way during one step.
    float2 place;
    float2 way;
    // In steps.
    float age;
    float life;
    // From 0 to 1, what makes it different from the others.
    float kind;
    float depth;
};

static const uint2 ParticleGrid = uint2(256, 128);

#endif
