// Finish: from linear light to what a screen can show, in the size of the window.
#include "Colors.hlsli"
#include "Exposure.hlsli"

Texture2D<float4> Picture : register(t0);
Texture2D<float2> Moved : register(t1);
Texture2D<float4> Glowing : register(t2);
StructuredBuffer<Brightness> Level : register(t3);
Texture2D<float4> Rays : register(t4);
Texture2D<float4> Sparks : register(t5);
RWTexture2D<float4> Wanted : register(u0);

// S. Hill's fit of the film curve by the Academy, simplified by K. Narkowicz.
float3 Film(float3 color)
{
    return saturate(color * (2.51 * color + 0.03) / (color * (2.43 * color + 0.59) + 0.14));
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 uv = (id.xy + 0.5) / ShownSize;
    // The glow belongs to the last step, and the picture may still be on its way there.
    const float2 origin = uv + Moved.SampleLevel(Smooth, uv, 0) * (1 - StepShare);
    const float2 screen = ToCenter(uv);
    // Red and blue drift apart toward the edges, like in an old lens.
    const float2 split = screen * dot(screen, screen) * ColorSplit * 4 / float2(Aspect(), 1);
    float3 color = float3(Picture.SampleLevel(Smooth, uv + split, 0).r, Picture.SampleLevel(Smooth, uv, 0).g,
                          Picture.SampleLevel(Smooth, uv - split, 0).b);
    const float3 glowing = Glowing.SampleLevel(Smooth, origin, 0).rgb;
    color = color * (1 - 0.12 * Glow) + glowing * 0.42 * Glow + Rays.SampleLevel(Smooth, origin, 0).rgb;
    // Already drawn for this very moment.
    color += Sparks.SampleLevel(Smooth, uv, 0).rgb;
    color *= ExposureFor(Level[0]);
    color *= 1 - 0.38 * smoothstep(0.35, 1.05, length(screen));
    const float gray = Luminance(color);
    color = max(gray + (color - gray) * Saturation, 0);
    color = 0.18 * pow(max(color / 0.18, 1e-6), Contrast);
    // Very bright light looks white, no matter which color it has.
    const float bright = Luminance(color);
    color = lerp(color, bright, 0.35 * smoothstep(2.5, 12, bright));
    if (Scanlines > 0)
    {
        // As many lines as a television had, softer where the picture is bright.
        const float beam = 0.5 + 0.5 * cos(uv.y * 6.28318 * 270);
        color *= lerp(1, 0.45 + 0.85 * beam, Scanlines * (1 - 0.6 * saturate(bright)));
    }
    Wanted[id.xy] = float4(Film(color * 0.8) * Light, 1);
}
