#include "LiquidFilm.h"

#include "LiquidInk.h"
#include "LiquidMove.h"
#include "LiquidPressure.h"
#include "LiquidProject.h"
#include "LiquidSource.h"
#include "RendererState.h"

namespace mirrie
{

namespace
{

// The movement may be coarse, the colors may not. Both do not depend on the size of the window, so that the
// film flows the same way everywhere.
constexpr PictureSize MovementGrid{320, 180};
constexpr PictureSize InkGrid{1280, 720};
// More hardly change anything one sees.
constexpr int PressureRounds = 24;

} // namespace

LiquidFilm::LiquidFilm(const FrameGraph& graph)
    : m_move{graph.Load(LiquidMoveCode)}, m_press{graph.Load(LiquidPressureCode)},
      m_project{graph.Load(LiquidProjectCode)}, m_flow{graph.Load(LiquidInkCode)},
      m_draw{graph.Load(LiquidSourceCode)}
{
    for (int turn = 0; turn < 2; ++turn)
    {
        m_velocity.Resize(graph.Device(), MovementGrid, DXGI_FORMAT_R32G32_FLOAT);
        m_pressure.Resize(graph.Device(), MovementGrid, DXGI_FORMAT_R32_FLOAT);
        m_ink.Resize(graph.Device(), InkGrid, DXGI_FORMAT_R16G16B16A16_FLOAT);
        m_velocity.Swap();
        m_pressure.Swap();
        m_ink.Swap();
    }
}

void LiquidFilm::Step(FrameGraph& graph, ID3D11ShaderResourceView* before)
{
    m_velocity.Swap();
    graph.Run(m_move, {graph.Noise(), m_velocity.Before().input.get()}, {m_velocity.Present().output.get()},
              MovementGrid);
    for (int round = 0; round < PressureRounds; ++round)
    {
        m_pressure.Swap();
        graph.Run(m_press, {nullptr, m_velocity.Present().input.get(), m_pressure.Before().input.get()},
                  {m_pressure.Present().output.get()}, MovementGrid);
    }
    m_velocity.Swap();
    graph.Run(m_project, {nullptr, m_velocity.Before().input.get(), m_pressure.Present().input.get()},
              {m_velocity.Present().output.get()}, MovementGrid);
    m_ink.Swap();
    graph.Run(m_flow,
              {graph.Noise(), m_velocity.Present().input.get(), m_ink.Before().input.get(),
               m_hasStarted ? nullptr : before},
              {m_ink.Present().output.get()}, InkGrid);
    m_hasStarted = true;
}

void LiquidFilm::Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
                      const PictureTexture& motion)
{
    graph.Run(m_draw,
              {graph.Noise(), inputs.bands, m_velocity.Present().input.get(), m_ink.Present().input.get()},
              {fresh.output.get(), motion.output.get()}, fresh.size);
}

void LiquidFilm::Carry(StateCarrier& carrier)
{
    m_velocity.Carry(carrier, DXGI_FORMAT_R32G32_FLOAT);
    m_pressure.Carry(carrier, DXGI_FORMAT_R32_FLOAT);
    m_ink.Carry(carrier, DXGI_FORMAT_R16G16B16A16_FLOAT);
    carrier.Carry(m_hasStarted);
}

} // namespace mirrie
