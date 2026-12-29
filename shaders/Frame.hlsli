// What every shader knows about the picture. Mirrors FrameConstants in FrameConstants.h.
#ifndef FRAME_HLSLI
#define FRAME_HLSLI

cbuffer Frame : register(b0)
{
    // StageValues.
    float4 Source[10];
    float4 Palette[5];
    float Zoom;
    float Turn;
    float Swirl;
    float Flow;
    float FlowScale;
    float Keep;
    float Detail;
    float HueTurn;
    float TearSize;
    float TearShare;
    float TearForce;
    float TearRepair;
    float Glow;
    float Contrast;
    float Saturation;
    float ColorSplit;
    float GlowWidth;
    float RayLight;
    float StreakLight;
    float ParticleShare;
    float ParticleSize;
    float ParticleLight;
    float ParticlePull;
    float ParticleDrift;
    float Trail;
    float Morph;
    float Scanlines;
    float Cover;

    // In seconds since the first step.
    float Time;
    // How much of the finished picture can be seen, from 0 to 1.
    float Light;
    // Of the picture that the stages work on, in pixels.
    float2 Size;
    // Of what is shown.
    float2 ShownSize;
    // How far the picture is on the way from the step before to the last one. 1 for a step itself.
    float StepShare;
    // Since the picture that was shown last.
    float ShownSeconds;
    uint Step;
    uint ShownNumber;
    uint IsGuarded;
    float End;
};

SamplerState Smooth : register(s0);
SamplerState Tiled : register(s1);

// How many times as wide as high.
float Aspect()
{
    return Size.x / Size.y;
}

// From the place in the picture to a place around its center, where the height goes from -0.5 to 0.5.
float2 ToCenter(float2 uv)
{
    return (uv - 0.5) * float2(Aspect(), 1);
}

float2 FromCenter(float2 place)
{
    return place / float2(Aspect(), 1) + 0.5;
}

// Whatever went wrong, it must not spread through the feedback. The comparison turns invalid numbers into 0.
float3 Sound(float3 color)
{
    return min(max(color, 0), 60);
}

#endif
