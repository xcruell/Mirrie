#include "PictureTexture.h"

#include <wil/result.h>

#include "RendererState.h"

namespace mirrie
{

PictureTexture PictureTexture::Create(ID3D11Device* device, PictureSize size, DXGI_FORMAT format)
{
    PictureTexture picture;
    picture.size = size;
    const CD3D11_TEXTURE2D_DESC description{
        format,      size.width,
        size.height, 1,
        1,           D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_RENDER_TARGET};
    THROW_IF_FAILED(device->CreateTexture2D(&description, nullptr, picture.texture.put()));
    THROW_IF_FAILED(device->CreateShaderResourceView(picture.texture.get(), nullptr, picture.input.put()));
    THROW_IF_FAILED(device->CreateUnorderedAccessView(picture.texture.get(), nullptr, picture.output.put()));
    THROW_IF_FAILED(device->CreateRenderTargetView(picture.texture.get(), nullptr, picture.target.put()));
    // What a new texture contains is not defined.
    wil::com_ptr<ID3D11DeviceContext> context;
    device->GetImmediateContext(context.put());
    constexpr FLOAT Black[4]{};
    context->ClearUnorderedAccessViewFloat(picture.output.get(), Black);
    return picture;
}

void PicturePair::Resize(ID3D11Device* device, PictureSize size, DXGI_FORMAT format)
{
    if (!m_pictures[0].texture)
    {
        m_pictures[1 - m_present] = PictureTexture::Create(device, size, format);
    }
    if (m_pictures[m_present].size != size)
    {
        m_pictures[m_present] = PictureTexture::Create(device, size, format);
    }
}

void PicturePair::Swap() noexcept
{
    m_present = 1 - m_present;
}

void PicturePair::Carry(StateCarrier& carrier, DXGI_FORMAT format)
{
    carrier.Carry(m_present);
    for (PictureTexture& picture : m_pictures)
    {
        carrier.Carry(picture, format);
    }
}

const PictureTexture& PicturePair::Present() const noexcept
{
    return m_pictures[m_present];
}

const PictureTexture& PicturePair::Before() const noexcept
{
    return m_pictures[1 - m_present];
}

} // namespace mirrie
