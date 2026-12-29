#pragma once

#include "PictureSource.h"

namespace mirrie
{

// Patterns that live: they grow, divide and push each other away by simple rules.
class GrowthColony : public PictureSource
{
public:
    explicit GrowthColony(const FrameGraph& graph);

    void Step(FrameGraph& graph, ID3D11ShaderResourceView* before) override;
    void Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
              const PictureTexture& motion) override;
    void Carry(StateCarrier& carrier) override;

private:
    ComputeShader m_grow;
    ComputeShader m_draw;
    PicturePair m_life;
    // As it was a step ago, for the moments between.
    PictureTexture m_stepBefore;
    bool m_hasStarted{};
};

} // namespace mirrie
