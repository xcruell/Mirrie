#pragma once

#include <array>

#include <d3d11.h>
#include <wil/com.h>

namespace mirrie
{

struct PictureSize
{
    UINT width{};
    UINT height{};

    bool operator==(const PictureSize&) const = default;
};

class StateCarrier;

// A picture on the graphics card that shaders read and write.
struct PictureTexture
{
    wil::com_ptr<ID3D11Texture2D> texture;
    wil::com_ptr<ID3D11ShaderResourceView> input;
    wil::com_ptr<ID3D11UnorderedAccessView> output;
    wil::com_ptr<ID3D11RenderTargetView> target;
    PictureSize size;

    // Black.
    [[nodiscard]] static PictureTexture Create(ID3D11Device* device, PictureSize size, DXGI_FORMAT format);
};

// The present picture and the one before, which take turns.
class PicturePair
{
public:
    // The next picture has this size. The one before keeps its own.
    void Resize(ID3D11Device* device, PictureSize size, DXGI_FORMAT format);
    void Swap() noexcept;

    void Carry(StateCarrier& carrier, DXGI_FORMAT format);

    [[nodiscard]] const PictureTexture& Present() const noexcept;
    [[nodiscard]] const PictureTexture& Before() const noexcept;

private:
    std::array<PictureTexture, 2> m_pictures;
    size_t m_present{};
};

} // namespace mirrie
