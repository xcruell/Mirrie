// Fills the volume of Noise.hlsli once at the start.
#include "Noise.hlsli"

RWTexture3D<float4> Volume : register(u0);

float4 Corner(int3 cell, float3 offset, int3 corner)
{
    const uint3 wrapped = uint3(cell + corner + 16) % 16;
    const float3 way = offset - corner;
    float4 values;
    [unroll] for (uint channel = 0; channel < 4; ++channel)
    {
        const float3 direction = Hash(uint3(wrapped.x + channel * 64, wrapped.yz)) * 2 - 1;
        values[channel] = dot(direction, way);
    }
    return values;
}

[numthreads(4, 4, 4)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint3 size;
    Volume.GetDimensions(size.x, size.y, size.z);
    const float3 place = (id + 0.5) / size * NoisePeriod;
    const int3 cell = int3(floor(place));
    const float3 offset = place - cell;
    const float3 soft = offset * offset * offset * (offset * (offset * 6 - 15) + 10);
    const float4 front = lerp(lerp(Corner(cell, offset, int3(0, 0, 0)), Corner(cell, offset, int3(1, 0, 0)), soft.x),
                              lerp(Corner(cell, offset, int3(0, 1, 0)), Corner(cell, offset, int3(1, 1, 0)), soft.x), soft.y);
    const float4 back = lerp(lerp(Corner(cell, offset, int3(0, 0, 1)), Corner(cell, offset, int3(1, 0, 1)), soft.x),
                             lerp(Corner(cell, offset, int3(0, 1, 1)), Corner(cell, offset, int3(1, 1, 1)), soft.x), soft.y);
    Volume[id] = lerp(front, back, soft.z) * 1.6;
}
