#include "GrowthColony.h"

#include "GrowthSource.h"
#include "GrowthStep.h"
#include "RendererState.h"
#include "Styles/GrowthRules.h"

namespace mirrie
{

namespace
{

// Decides how large the patterns are, so it is the same for every window.
constexpr PictureSize LifeGrid{640, 360};
constexpr DXGI_FORMAT LifeFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;

} // namespace

GrowthColony::GrowthColony(const FrameGraph& graph)
    : m_grow{graph.Load(GrowthStepCode)}, m_draw{graph.Load(GrowthSourceCode)},
      m_stepBefore{PictureTexture::Create(graph.Device(), LifeGrid, LifeFormat)}
{
    for (int turn = 0; turn < 2; ++turn)
    {
        m_life.Resize(graph.Device(), LifeGrid, LifeFormat);
        m_life.Swap();
    }
}

void GrowthColony::Step(FrameGraph& graph, ID3D11ShaderResourceView* before)
{
    graph.Context()->CopyResource(m_stepBefore.texture.get(), m_life.Present().texture.get());
    for (int round = 0; round < GrowthRules::RoundsPerStep; ++round)
    {
        m_life.Swap();
        graph.Run(m_grow, {graph.Noise(), m_life.Before().input.get(), m_hasStarted ? nullptr : before},
                  {m_life.Present().output.get()}, LifeGrid);
        m_hasStarted = true;
    }
}

void GrowthColony::Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
                        const PictureTexture& motion)
{
    graph.Run(m_draw, {graph.Noise(), inputs.bands, m_life.Present().input.get(), m_stepBefore.input.get()},
              {fresh.output.get(), motion.output.get()}, fresh.size);
}

void GrowthColony::Carry(StateCarrier& carrier)
{
    m_life.Carry(carrier, LifeFormat);
    carrier.Carry(m_stepBefore, LifeFormat);
    carrier.Carry(m_hasStarted);
}

} // namespace mirrie
