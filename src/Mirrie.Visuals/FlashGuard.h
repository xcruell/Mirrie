#pragma once

#include "FrameGraph.h"

namespace mirrie
{

// The last stage of every picture. Large areas must not flash more than three times a second, as WCAG 2.3.1
// demands, and saturated red even less. Where a large area would do so at once, it stays darker instead, like
// sound in a limiter. Everything else stays as it is, and nothing gets blurred.
//
// Cells of the picture count how often their light turns between brighter and darker. Watches the finished
// picture, so no style can get around it. This lowers the risk but is no medical guarantee.
class FlashGuard
{
public:
    explicit FlashGuard(const FrameGraph& graph);

    // Turns the wanted picture into the one to show. The constants tell the size and the time since the last
    // one.
    void Run(FrameGraph& graph, const PictureTexture& wanted);
    // How often each cell has flashed lately.
    void Carry(StateCarrier& carrier);
    [[nodiscard]] const PictureTexture& Shown() const noexcept;

private:
    ComputeShader m_measure;
    ComputeShader m_area;
    ComputeShader m_limit;
    ComputeShader m_spread;
    ComputeShader m_apply;
    ComputeShader m_follow;
    wil::com_ptr<ID3D11ShaderResourceView> m_cells;
    wil::com_ptr<ID3D11UnorderedAccessView> m_cellsOutput;
    PictureTexture m_values;
    PictureTexture m_rising;
    PictureTexture m_shares;
    PictureTexture m_gains;
    PictureTexture m_holds;
    PictureTexture m_spreadOut;
    PictureTexture m_shown;
};

} // namespace mirrie
