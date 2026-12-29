#pragma once

#include "PictureSource.h"

namespace mirrie
{

// A film of oil that really flows: its movement is calculated, on a coarse grid, and carries the colors.
class LiquidFilm : public PictureSource
{
public:
    explicit LiquidFilm(const FrameGraph& graph);

    void Step(FrameGraph& graph, ID3D11ShaderResourceView* before) override;
    void Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
              const PictureTexture& motion) override;
    void Carry(StateCarrier& carrier) override;

private:
    ComputeShader m_move;
    ComputeShader m_press;
    ComputeShader m_project;
    ComputeShader m_flow;
    ComputeShader m_draw;
    PicturePair m_velocity;
    PicturePair m_pressure;
    PicturePair m_ink;
    bool m_hasStarted{};
};

} // namespace mirrie
