// The way to the screen: the colors as it expects them, and a fine noise that hides the steps between them.
#include "Colors.hlsli"
#include "Noise.hlsli"

Texture2D<float4> Shown : register(t1);

float4 main(float4 position : SV_Position) : SV_Target
{
    const uint2 pixel = uint2(position.xy);
    const float3 first = Hash(uint3(pixel, ShownNumber));
    const float3 second = Hash(uint3(pixel, ShownNumber + 77777));
    return float4(ToScreen(Shown[pixel].rgb) + (first - second) / 255, 1);
}
