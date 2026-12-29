#include "OffscreenPicture.h"

#include <cstring>

#include <wil/result.h>

namespace mirrie
{

OffscreenPicture::OffscreenPicture(GraphicsDevice graphics, PictureSize size)
    : m_graphics{std::move(graphics)}, m_size{size}
{
    CD3D11_TEXTURE2D_DESC description{DXGI_FORMAT_R8G8B8A8_UNORM, size.width, size.height, 1, 1,
                                      D3D11_BIND_RENDER_TARGET};
    THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&description, nullptr, m_picture.put()));
    THROW_IF_FAILED(m_graphics.device->CreateRenderTargetView(m_picture.get(), nullptr, m_target.put()));
    description.BindFlags = 0;
    description.Usage = D3D11_USAGE_STAGING;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&description, nullptr, m_copy.put()));
}

ID3D11RenderTargetView* OffscreenPicture::Target() const noexcept
{
    return m_target.get();
}

PictureSize OffscreenPicture::Size() const noexcept
{
    return m_size;
}

std::vector<uint32_t> OffscreenPicture::Read() const
{
    m_graphics.context->CopyResource(m_copy.get(), m_picture.get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    THROW_IF_FAILED(m_graphics.context->Map(m_copy.get(), 0, D3D11_MAP_READ, 0, &mapped));
    std::vector<uint32_t> pixels(size_t{m_size.width} * m_size.height);
    for (UINT line = 0; line < m_size.height; ++line)
    {
        std::memcpy(pixels.data() + size_t{line} * m_size.width,
                    static_cast<const std::byte*>(mapped.pData) + size_t{line} * mapped.RowPitch,
                    m_size.width * sizeof(uint32_t));
    }
    m_graphics.context->Unmap(m_copy.get(), 0);
    return pixels;
}

} // namespace mirrie
