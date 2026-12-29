#include "VideoFrames.h"

#include <cstring>

#include <wil/result.h>

#include "VideoPixels.h"

namespace mirrie
{

VideoFrames::VideoFrames(GraphicsDevice graphics, PictureSize size)
    : m_graphics{std::move(graphics)}, m_size{size}
{
    THROW_IF_FAILED(m_graphics.device->CreateComputeShader(VideoPixelsCode, sizeof(VideoPixelsCode), nullptr,
                                                           m_convert.put()));
    CD3D11_TEXTURE2D_DESC description{DXGI_FORMAT_R8_UNORM,       size.width, size.height * 3 / 2, 1, 1,
                                      D3D11_BIND_UNORDERED_ACCESS};
    THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&description, nullptr, m_converted.put()));
    THROW_IF_FAILED(m_graphics.device->CreateUnorderedAccessView(m_converted.get(), nullptr, m_output.put()));
    description.BindFlags = 0;
    description.Usage = D3D11_USAGE_STAGING;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    for (Copy& copy : m_copies)
    {
        THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&description, nullptr, copy.texture.put()));
    }
}

void VideoFrames::Add(FrameGraph& graph, const PictureTexture& shown, int64_t number)
{
    if (m_count == m_copies.size())
    {
        m_ready.push_back(*Read(m_copies[m_first], true));
        m_first = (m_first + 1) % m_copies.size();
        --m_count;
    }
    graph.Run(m_convert, {nullptr, shown.input.get()}, {m_output.get()},
              {m_size.width, m_size.height * 3 / 2});
    Copy& copy = m_copies[(m_first + m_count) % m_copies.size()];
    copy.number = number;
    m_graphics.context->CopyResource(copy.texture.get(), m_converted.get());
    ++m_count;
}

std::optional<VideoFrame> VideoFrames::Take(bool mayWait)
{
    if (!m_ready.empty())
    {
        VideoFrame frame = std::move(m_ready.front());
        m_ready.erase(m_ready.begin());
        return frame;
    }
    if (m_count == 0)
    {
        return std::nullopt;
    }
    std::optional<VideoFrame> frame = Read(m_copies[m_first], mayWait);
    if (frame)
    {
        m_first = (m_first + 1) % m_copies.size();
        --m_count;
    }
    return frame;
}

std::optional<VideoFrame> VideoFrames::Read(const Copy& copy, bool mayWait) const
{
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const HRESULT result = m_graphics.context->Map(copy.texture.get(), 0, D3D11_MAP_READ,
                                                   mayWait ? 0 : D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
    if (result == DXGI_ERROR_WAS_STILL_DRAWING)
    {
        return std::nullopt;
    }
    THROW_IF_FAILED(result);
    const UINT lines = m_size.height * 3 / 2;
    VideoFrame frame{.number = copy.number, .pixels = std::vector<std::byte>(size_t{m_size.width} * lines)};
    for (UINT line = 0; line < lines; ++line)
    {
        std::memcpy(frame.pixels.data() + size_t{line} * m_size.width,
                    static_cast<const std::byte*>(mapped.pData) + size_t{line} * mapped.RowPitch,
                    m_size.width);
    }
    m_graphics.context->Unmap(copy.texture.get(), 0);
    return frame;
}

} // namespace mirrie
