#pragma once

#include <cstdint>
#include <vector>

#include "GraphicsDevice.h"
#include "PictureTexture.h"

namespace mirrie
{

// A target without a window, whose pixels can be read. For previews and tests, later for videos.
class OffscreenPicture
{
public:
    OffscreenPicture(GraphicsDevice graphics, PictureSize size);

    [[nodiscard]] ID3D11RenderTargetView* Target() const noexcept;
    [[nodiscard]] PictureSize Size() const noexcept;
    // Red, green, blue and one unused byte for each pixel, line by line from the top. Waits for the graphics
    // card.
    [[nodiscard]] std::vector<uint32_t> Read() const;

private:
    GraphicsDevice m_graphics;
    PictureSize m_size;
    wil::com_ptr<ID3D11Texture2D> m_picture;
    wil::com_ptr<ID3D11Texture2D> m_copy;
    wil::com_ptr<ID3D11RenderTargetView> m_target;
};

} // namespace mirrie
