#include "PictureSource.h"

#include <span>

#include <wil/result.h>

#include "AbyssSource.h"
#include "AuroraSource.h"
#include "CrystalSource.h"
#include "DatamoshSource.h"
#include "FerrofluidSource.h"
#include "FractalSource.h"
#include "GrowthColony.h"
#include "HorizonSource.h"
#include "LiquidFilm.h"
#include "SignalSource.h"
#include "SpectrogramSource.h"
#include "WarSource.h"
#include "WormholeSource.h"

namespace mirrie
{

namespace
{

// Everything follows from the values of the style and the music.
class ShaderSource : public PictureSource
{
public:
    explicit ShaderSource(ComputeShader shader) noexcept : m_shader{std::move(shader)} {}

    void Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
              const PictureTexture& motion) override
    {
        graph.Run(m_shader, {graph.Noise(), inputs.bands, inputs.tones, inputs.images},
                  {fresh.output.get(), motion.output.get()}, fresh.size);
    }

private:
    ComputeShader m_shader;
};

} // namespace

void PictureSource::Step(FrameGraph&, ID3D11ShaderResourceView*) {}

void PictureSource::Carry(StateCarrier&) {}

std::unique_ptr<PictureSource> PictureSource::Create(StyleId style, const FrameGraph& graph)
{
    const auto drawnBy = [&graph](std::span<const BYTE> code) {
        return std::make_unique<ShaderSource>(graph.Load(code));
    };
    switch (style)
    {
    case StyleId::Aurora:
        return drawnBy(AuroraSourceCode);
    case StyleId::Wormhole:
        return drawnBy(WormholeSourceCode);
    case StyleId::LiquidCrystal:
        return drawnBy(CrystalSourceCode);
    case StyleId::Melt:
        return std::make_unique<LiquidFilm>(graph);
    case StyleId::Growth:
        return std::make_unique<GrowthColony>(graph);
    case StyleId::FractalDive:
        return drawnBy(FractalSourceCode);
    case StyleId::Signal:
        return drawnBy(SignalSourceCode);
    case StyleId::EventHorizon:
        return drawnBy(HorizonSourceCode);
    case StyleId::WarInSpace:
        return drawnBy(WarSourceCode);
    case StyleId::Spectrogram:
        return drawnBy(SpectrogramSourceCode);
    case StyleId::Ferrofluid:
        return drawnBy(FerrofluidSourceCode);
    case StyleId::Abyss:
        return drawnBy(AbyssSourceCode);
    case StyleId::Datamosh:
        return drawnBy(DatamoshSourceCode);
    }
    FAIL_FAST();
}

} // namespace mirrie
