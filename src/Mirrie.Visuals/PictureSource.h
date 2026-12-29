#pragma once

#include <memory>

#include "FrameGraph.h"
#include "Styles/StyleCatalog.h"

namespace mirrie
{

// What the sources get to see, each at a register of its own after the noise.
struct SourceInputs
{
    // The bands of the spectrum over the last steps, and the same in finer tones.
    ID3D11ShaderResourceView* bands{};
    ID3D11ShaderResourceView* tones{};
    // Images that a style may take apart. Null if there are none.
    ID3D11ShaderResourceView* images{};
};

// Where the new light of a style comes from. Belongs to the thread that draws, like everything here.
class PictureSource
{
public:
    [[nodiscard]] static std::unique_ptr<PictureSource> Create(StyleId style, const FrameGraph& graph);

    virtual ~PictureSource() = default;

    // For sources that develop by themselves. before is the last picture of the style before, out of which
    // the first step may grow.
    virtual void Step(FrameGraph& graph, ID3D11ShaderResourceView* before);
    // For the step and for any moment on the way to it, as the constants say. Everything has the size of
    // fresh.
    virtual void Draw(FrameGraph& graph, const SourceInputs& inputs, const PictureTexture& fresh,
                      const PictureTexture& motion) = 0;
    // Whatever the next step builds on.
    virtual void Carry(StateCarrier& carrier);
};

} // namespace mirrie
