// The way into a video: NV12 in one tall texture, above the brightness of each pixel, below the colors of every four of
// them, as BT.709 demands it. The fine noise hides the steps between dark colors, which encoders love to make visible.
#include "Colors.hlsli"
#include "Noise.hlsli"

Texture2D<float4> Shown : register(t1);
RWTexture2D<unorm float> Frame : register(u0);

// pixel may lie between two of them.
float3 ColorAt(float2 pixel, float2 size)
{
    float2 shown;
    Shown.GetDimensions(shown.x, shown.y);
    // Fits the picture into the frame. What is left over stays black.
    const float2 scale = shown / size;
    const float2 uv = 0.5 + (pixel / size - 0.5) * size * max(scale.x, scale.y) / shown;
    const float isInside = all(uv > 0) && all(uv < 1) ? 1 : 0;
    return ToScreen(Shown.SampleLevel(Smooth, uv, 0).rgb) * isInside;
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 size;
    Frame.GetDimensions(size.x, size.y);
    size.y = size.y * 2 / 3;
    const float noise = (Hash(uint3(id.xy, ShownNumber)).x - Hash(uint3(id.xy, ShownNumber + 77777)).x) / 255;
    if (id.y < (uint)size.y)
    {
        const float brightness = Luminance(ColorAt(id.xy + 0.5, size));
        Frame[id.xy] = (16 + 219 * saturate(brightness + noise)) / 255;
        return;
    }
    // Colors lie on the left one of two pixels, and between two lines.
    const float2 pixel = float2((id.x & ~1u) + 0.5, (id.y - (uint)size.y) * 2 + 1);
    const float3 color = ColorAt(pixel, size);
    const float brightness = Luminance(color);
    const float difference = (id.x & 1) == 0 ? (color.b - brightness) / 1.8556 : (color.r - brightness) / 1.5748;
    Frame[id.xy] = (128 + 224 * clamp(difference + noise, -0.5, 0.5)) / 255;
}
