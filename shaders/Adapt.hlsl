// Finish: follows how bright the picture is, slowly like an eye.
#include "Colors.hlsli"
#include "Exposure.hlsli"

Texture2D<float4> Smallest : register(t0);
RWStructuredBuffer<Brightness> Level : register(u0);

[numthreads(1, 1, 1)]
void main()
{
    float2 size;
    Smallest.GetDimensions(size.x, size.y);
    float sum = 0;
    for (uint y = 0; y < (uint)size.y; ++y)
    {
        for (uint x = 0; x < (uint)size.x; ++x)
        {
            sum += Luminance(Smallest[uint2(x, y)].rgb);
        }
    }
    const float present = sum / (size.x * size.y);
    const float before = Level[0].usual;
    Level[0].usual = before > 0 ? lerp(before, present, 0.012) : max(present, 1e-4);
}
