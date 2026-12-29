#include "RendererState.h"

#include <cstring>

#include <wil/result.h>

namespace mirrie
{

namespace
{

UINT BytesPerPixel(DXGI_FORMAT format)
{
    switch (format)
    {
    case DXGI_FORMAT_R32G32B32A32_FLOAT:
        return 16;
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
    case DXGI_FORMAT_R32G32_FLOAT:
        return 8;
    case DXGI_FORMAT_R32_FLOAT:
    case DXGI_FORMAT_R16G16_FLOAT:
        return 4;
    case DXGI_FORMAT_R8_UNORM:
        return 1;
    default:
        THROW_HR(E_NOTIMPL);
    }
}

} // namespace

StateCarrier::StateCarrier(GraphicsDevice graphics, RendererState* taken, const RendererState* given) noexcept
    : m_graphics{std::move(graphics)}, m_taken{taken}, m_given{given}
{
}

StateCarrier StateCarrier::Taking(GraphicsDevice graphics, RendererState& state)
{
    return {std::move(graphics), &state, nullptr};
}

StateCarrier StateCarrier::Giving(GraphicsDevice graphics, const RendererState& state)
{
    return {std::move(graphics), nullptr, &state};
}

bool StateCarrier::IsGiving() const noexcept
{
    return m_given != nullptr;
}

void StateCarrier::CarryBytes(std::span<std::byte> bytes)
{
    if (m_taken)
    {
        m_taken->contents.emplace_back(bytes.begin(), bytes.end());
        return;
    }
    const std::vector<std::byte>& content = m_given->contents.at(m_next++);
    THROW_HR_IF(E_UNEXPECTED, content.size() != bytes.size());
    std::memcpy(bytes.data(), content.data(), bytes.size());
}

void StateCarrier::Carry(ID3D11View* view)
{
    wil::com_ptr<ID3D11Resource> resource;
    view->GetResource(resource.put());
    if (const auto buffer = resource.try_query<ID3D11Buffer>())
    {
        CarryBuffer(buffer.get());
        return;
    }
    Carry(resource.query<ID3D11Texture2D>().get());
}

void StateCarrier::CarryBuffer(ID3D11Buffer* buffer)
{
    D3D11_BUFFER_DESC description;
    buffer->GetDesc(&description);
    if (m_given)
    {
        const std::vector<std::byte>& content = m_given->contents.at(m_next++);
        THROW_HR_IF(E_UNEXPECTED, content.size() != description.ByteWidth);
        m_graphics.context->UpdateSubresource(buffer, 0, nullptr, content.data(), 0, 0);
        return;
    }
    const CD3D11_BUFFER_DESC copied{description.ByteWidth, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ};
    wil::com_ptr<ID3D11Buffer> copy;
    THROW_IF_FAILED(m_graphics.device->CreateBuffer(&copied, nullptr, copy.put()));
    m_graphics.context->CopyResource(copy.get(), buffer);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    THROW_IF_FAILED(m_graphics.context->Map(copy.get(), 0, D3D11_MAP_READ, 0, &mapped));
    const auto* const start = static_cast<const std::byte*>(mapped.pData);
    m_taken->contents.emplace_back(start, start + description.ByteWidth);
    m_graphics.context->Unmap(copy.get(), 0);
}

std::vector<std::byte> StateCarrier::Read(ID3D11Texture2D* texture) const
{
    D3D11_TEXTURE2D_DESC description;
    texture->GetDesc(&description);
    const CD3D11_TEXTURE2D_DESC copied{description.Format,  description.Width,    description.Height, 1, 1, 0,
                                       D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ};
    wil::com_ptr<ID3D11Texture2D> copy;
    THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&copied, nullptr, copy.put()));
    m_graphics.context->CopyResource(copy.get(), texture);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    THROW_IF_FAILED(m_graphics.context->Map(copy.get(), 0, D3D11_MAP_READ, 0, &mapped));
    const size_t line = size_t{description.Width} * BytesPerPixel(description.Format);
    std::vector<std::byte> content(line * description.Height);
    for (UINT row = 0; row < description.Height; ++row)
    {
        std::memcpy(content.data() + row * line,
                    static_cast<const std::byte*>(mapped.pData) + size_t{row} * mapped.RowPitch, line);
    }
    m_graphics.context->Unmap(copy.get(), 0);
    return content;
}

void StateCarrier::Carry(ID3D11Texture2D* texture)
{
    if (m_taken)
    {
        m_taken->contents.push_back(Read(texture));
        return;
    }
    D3D11_TEXTURE2D_DESC description;
    texture->GetDesc(&description);
    const UINT line = description.Width * BytesPerPixel(description.Format);
    const std::vector<std::byte>& content = m_given->contents.at(m_next++);
    THROW_HR_IF(E_UNEXPECTED, content.size() != size_t{line} * description.Height);
    m_graphics.context->UpdateSubresource(texture, 0, nullptr, content.data(), line, 0);
}

void StateCarrier::Carry(PictureTexture& picture, DXGI_FORMAT format)
{
    PictureSize size = picture.size;
    Carry(size);
    if (size.width == 0)
    {
        return;
    }
    if (picture.size != size)
    {
        picture = PictureTexture::Create(m_graphics.device.get(), size, format);
    }
    Carry(picture.texture.get());
}

} // namespace mirrie
