#include "FlashGuard.h"

#include <vector>

#include <wil/result.h>

#include "FlashApply.h"
#include "FlashArea.h"
#include "FlashFollow.h"
#include "FlashLimit.h"
#include "FlashMeasure.h"
#include "FlashSpread.h"
#include "RendererState.h"

namespace mirrie
{

namespace
{

// As in Flash.hlsli.
constexpr PictureSize CellCount{48, 32};
constexpr UINT CellSize = 14 * sizeof(float);

} // namespace

FlashGuard::FlashGuard(const FrameGraph& graph)
    : m_measure{graph.Load(FlashMeasureCode)}, m_area{graph.Load(FlashAreaCode)},
      m_limit{graph.Load(FlashLimitCode)}, m_spread{graph.Load(FlashSpreadCode)},
      m_apply{graph.Load(FlashApplyCode)}, m_follow{graph.Load(FlashFollowCode)},
      m_values{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)},
      m_rising{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)},
      m_shares{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)},
      m_gains{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)},
      m_holds{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)},
      m_spreadOut{PictureTexture::Create(graph.Device(), CellCount, DXGI_FORMAT_R16G16_FLOAT)}
{
    const CD3D11_BUFFER_DESC description{CellCount.width * CellCount.height * CellSize,
                                         D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS,
                                         D3D11_USAGE_DEFAULT,
                                         0,
                                         D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,
                                         CellSize};
    const std::vector<std::byte> zeros(description.ByteWidth);
    const D3D11_SUBRESOURCE_DATA start{.pSysMem = zeros.data()};
    wil::com_ptr<ID3D11Buffer> buffer;
    THROW_IF_FAILED(graph.Device()->CreateBuffer(&description, &start, buffer.put()));
    THROW_IF_FAILED(graph.Device()->CreateShaderResourceView(buffer.get(), nullptr, m_cells.put()));
    THROW_IF_FAILED(graph.Device()->CreateUnorderedAccessView(buffer.get(), nullptr, m_cellsOutput.put()));
}

void FlashGuard::Run(FrameGraph& graph, const PictureTexture& wanted)
{
    if (m_shown.size != wanted.size)
    {
        m_shown = PictureTexture::Create(graph.Device(), wanted.size, DXGI_FORMAT_R16G16B16A16_FLOAT);
    }
    graph.Run(m_measure, {wanted.input.get(), m_cells.get()}, {m_values.output.get(), m_rising.output.get()},
              CellCount);
    graph.Run(m_area, {m_rising.input.get()}, {m_shares.output.get()}, CellCount);
    graph.Run(m_limit, {m_values.input.get(), m_shares.input.get(), m_cells.get()},
              {m_gains.output.get(), m_holds.output.get()}, CellCount);
    graph.Run(m_spread, {m_gains.input.get()}, {m_spreadOut.output.get()}, CellCount);
    graph.Run(m_apply, {wanted.input.get(), m_spreadOut.input.get()}, {m_shown.output.get()}, wanted.size);
    graph.Run(m_follow, {m_shown.input.get(), m_values.input.get(), m_gains.input.get(), m_holds.input.get()},
              {m_cellsOutput.get()}, CellCount);
}

void FlashGuard::Carry(StateCarrier& carrier)
{
    carrier.Carry(m_cells.get());
}

const PictureTexture& FlashGuard::Shown() const noexcept
{
    return m_shown;
}

} // namespace mirrie
