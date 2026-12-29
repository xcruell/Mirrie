#pragma once

#include <cstddef>
#include <span>
#include <type_traits>
#include <vector>

#include "GraphicsDevice.h"
#include "PictureTexture.h"

namespace mirrie
{

// Everything that a renderer has drawn so far and builds on, in the memory of the computer. Leads to the same
// pictures on another device too.
struct RendererState
{
    std::vector<std::vector<std::byte>> contents;
};

// Carries that from the graphics card into the memory, or back. Whoever keeps something hands over all of it
// in one function that serves both ways, so the order can never differ.
class StateCarrier
{
public:
    [[nodiscard]] static StateCarrier Taking(GraphicsDevice graphics, RendererState& state);
    [[nodiscard]] static StateCarrier Giving(GraphicsDevice graphics, const RendererState& state);

    [[nodiscard]] bool IsGiving() const noexcept;
    // Has to exist on both sides in the same size.
    void Carry(ID3D11View* view);
    void Carry(ID3D11Texture2D* texture);
    // Gets the size that it had.
    void Carry(PictureTexture& picture, DXGI_FORMAT format);

    template <typename Value>
        requires std::is_trivially_copyable_v<Value> && (!std::is_pointer_v<Value>)
    void Carry(Value& value)
    {
        CarryBytes(std::as_writable_bytes(std::span{&value, 1}));
    }

private:
    StateCarrier(GraphicsDevice graphics, RendererState* taken, const RendererState* given) noexcept;

    void CarryBytes(std::span<std::byte> bytes);
    void CarryBuffer(ID3D11Buffer* buffer);
    [[nodiscard]] std::vector<std::byte> Read(ID3D11Texture2D* texture) const;

    GraphicsDevice m_graphics;
    // One of them.
    RendererState* m_taken;
    const RendererState* m_given;
    size_t m_next{};
};

} // namespace mirrie
