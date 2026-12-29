#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "FrameGraph.h"

namespace mirrie
{

struct VideoFrame
{
    int64_t number{};
    // NV12 without gaps, as encoders want it: the brightness of all pixels, then the colors of every four.
    std::vector<std::byte> pixels;
};

// Turns shown pictures into the frames of a video. They arrive a little later, so that nobody has to wait for
// the graphics card. A picture of another shape gets black bars.
class VideoFrames
{
public:
    // The size has to be even.
    VideoFrames(GraphicsDevice graphics, PictureSize size);

    // Waits if too many have not been taken yet.
    void Add(FrameGraph& graph, const PictureTexture& shown, int64_t number);
    // In the order in which they were added. None if there is none left, or if it is not ready yet.
    [[nodiscard]] std::optional<VideoFrame> Take(bool mayWait);

private:
    // On its way from the graphics card.
    struct Copy
    {
        wil::com_ptr<ID3D11Texture2D> texture;
        int64_t number{};
    };

    [[nodiscard]] std::optional<VideoFrame> Read(const Copy& copy, bool mayWait) const;

    GraphicsDevice m_graphics;
    PictureSize m_size;
    ComputeShader m_convert;
    wil::com_ptr<ID3D11Texture2D> m_converted;
    wil::com_ptr<ID3D11UnorderedAccessView> m_output;
    std::array<Copy, 6> m_copies;
    size_t m_first{};
    size_t m_count{};
    // Read already, because there was no space left.
    std::vector<VideoFrame> m_ready;
};

} // namespace mirrie
