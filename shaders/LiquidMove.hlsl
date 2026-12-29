// Liquid, first part: it carries its own movement along, and is stirred. After J. Stam, "Stable Fluids", 1999.
#include "Liquid.hlsli"
#include "Noise.hlsli"

Texture2D<float2> VelocityBefore : register(t1);
RWTexture2D<float2> Velocity : register(u0);

float CurlAt(float2 uv, float2 texel)
{
    const float right = VelocityAt(VelocityBefore, uv + float2(texel.x, 0)).y;
    const float left = VelocityAt(VelocityBefore, uv - float2(texel.x, 0)).y;
    const float below = VelocityAt(VelocityBefore, uv + float2(0, texel.y)).x;
    const float above = VelocityAt(VelocityBefore, uv - float2(0, texel.y)).x;
    return (right - left - below + above) / 2;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 texel;
    const float2 uv = PlaceOf(id.xy, VelocityBefore, texel);
    const float2 screen = ToCenter(uv);
    const float2 aspect = float2(Aspect(), 1);
    float2 velocity = VelocityAt(VelocityBefore, uv - VelocityAt(VelocityBefore, uv) / aspect);
    velocity *= Source[0].z;

    // Small eddies would be lost in the coarse grid, so they get their strength back.
    const float curl = CurlAt(uv, texel);
    const float2 slope = float2(abs(CurlAt(uv + float2(texel.x, 0), texel)) - abs(CurlAt(uv - float2(texel.x, 0), texel)),
                                abs(CurlAt(uv + float2(0, texel.y), texel)) - abs(CurlAt(uv - float2(0, texel.y), texel)));
    const float2 inward = slope / (length(slope) + 1e-6);
    velocity += Source[0].w * float2(inward.y, -inward.x) * curl;

    velocity += Source[1].x * Current(screen * Source[1].y, Source[0].x * 0.08 + Source[0].y);
    for (int stirrer = 0; stirrer < 4; ++stirrer)
    {
        const float4 values = Source[3 + stirrer];
        const float2 off = screen - values.xy;
        const float reach = Source[8][stirrer];
        const float near = exp(-dot(off, off) / (reach * reach));
        // Pushes ahead, and turns around itself.
        velocity += near * (values.zw * 0.25 + Source[7][stirrer] * float2(-off.y, off.x));
    }
    // Calm at the edges, so that nothing piles up there.
    const float2 fromEdge = min(uv, 1 - uv) * aspect;
    velocity *= smoothstep(0, 0.05, min(fromEdge.x, fromEdge.y) + 0.02);
    Velocity[id.xy] = clamp(velocity, -0.05, 0.05);
}
