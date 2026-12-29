#pragma once

#include <initializer_list>
#include <span>

#include "FrameConstants.h"
#include "GraphicsDevice.h"
#include "PictureTexture.h"

namespace mirrie
{

using ComputeShader = wil::com_ptr<ID3D11ComputeShader>;

// Runs the stages of a picture one after the other. All of them share the constants and the noise.
class FrameGraph
{
public:
    explicit FrameGraph(GraphicsDevice graphics);

    [[nodiscard]] ID3D11Device* Device() const noexcept;
    [[nodiscard]] ID3D11DeviceContext* Context() const noexcept;
    [[nodiscard]] ID3D11ShaderResourceView* Noise() const noexcept;
    [[nodiscard]] ComputeShader Load(std::span<const BYTE> code) const;

    void SetConstants(const FrameConstants& constants);
    // Once for each pixel of the size. inputs and outputs in the order of their registers.
    void Run(const ComputeShader& shader, std::initializer_list<ID3D11ShaderResourceView*> inputs,
             std::initializer_list<ID3D11UnorderedAccessView*> outputs, PictureSize size);

    // Covers the whole target with this pixel shader, which reads input at its second register.
    void Paint(ID3D11RenderTargetView* target, PictureSize size, ID3D11PixelShader* shader,
               ID3D11ShaderResourceView* input);

    // Adds many small areas to the target. The vertex shader gets four corners for each and reads input at
    // its first register.
    void AddParticles(const PictureTexture& target, UINT count, ID3D11VertexShader* corners,
                      ID3D11PixelShader* shader, ID3D11ShaderResourceView* input);

private:
    void FillNoise();

    GraphicsDevice m_graphics;
    wil::com_ptr<ID3D11Buffer> m_constants;
    wil::com_ptr<ID3D11VertexShader> m_cover;
    wil::com_ptr<ID3D11BlendState> m_adding;
    wil::com_ptr<ID3D11RasterizerState> m_bothSides;
    wil::com_ptr<ID3D11SamplerState> m_smooth;
    wil::com_ptr<ID3D11SamplerState> m_tiled;
    wil::com_ptr<ID3D11ShaderResourceView> m_noise;
};

} // namespace mirrie
