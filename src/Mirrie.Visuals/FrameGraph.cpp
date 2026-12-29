#include "FrameGraph.h"

#include <wil/result.h>

#include "NoiseField.h"
#include "PresentVertex.h"

namespace mirrie
{

FrameGraph::FrameGraph(GraphicsDevice graphics) : m_graphics{std::move(graphics)}
{
    const CD3D11_BUFFER_DESC constants{sizeof(FrameConstants), D3D11_BIND_CONSTANT_BUFFER};
    THROW_IF_FAILED(Device()->CreateBuffer(&constants, nullptr, m_constants.put()));
    CD3D11_SAMPLER_DESC sampler{CD3D11_DEFAULT{}};
    THROW_IF_FAILED(Device()->CreateSamplerState(&sampler, m_smooth.put()));
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    THROW_IF_FAILED(Device()->CreateSamplerState(&sampler, m_tiled.put()));
    THROW_IF_FAILED(
        Device()->CreateVertexShader(PresentVertexCode, sizeof(PresentVertexCode), nullptr, m_cover.put()));
    CD3D11_BLEND_DESC adding{CD3D11_DEFAULT{}};
    adding.RenderTarget[0].BlendEnable = TRUE;
    adding.RenderTarget[0].SrcBlend = adding.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    THROW_IF_FAILED(Device()->CreateBlendState(&adding, m_adding.put()));
    CD3D11_RASTERIZER_DESC bothSides{CD3D11_DEFAULT{}};
    bothSides.CullMode = D3D11_CULL_NONE;
    THROW_IF_FAILED(Device()->CreateRasterizerState(&bothSides, m_bothSides.put()));
    FillNoise();
}

ID3D11Device* FrameGraph::Device() const noexcept
{
    return m_graphics.device.get();
}

ID3D11DeviceContext* FrameGraph::Context() const noexcept
{
    return m_graphics.context.get();
}

ID3D11ShaderResourceView* FrameGraph::Noise() const noexcept
{
    return m_noise.get();
}

ComputeShader FrameGraph::Load(std::span<const BYTE> code) const
{
    ComputeShader shader;
    THROW_IF_FAILED(Device()->CreateComputeShader(code.data(), code.size(), nullptr, shader.put()));
    return shader;
}

void FrameGraph::SetConstants(const FrameConstants& constants)
{
    Context()->UpdateSubresource(m_constants.get(), 0, nullptr, &constants, 0, 0);
}

void FrameGraph::Run(const ComputeShader& shader, std::initializer_list<ID3D11ShaderResourceView*> inputs,
                     std::initializer_list<ID3D11UnorderedAccessView*> outputs, PictureSize size)
{
    constexpr UINT GroupSize = 8;
    constexpr UINT MostInputs = 8;
    constexpr UINT MostOutputs = 4;
    // Whatever is not taken away again afterwards would read as black in the next stage.
    FAIL_FAST_IF(inputs.size() > MostInputs || outputs.size() > MostOutputs);
    ID3D11Buffer* const constants = m_constants.get();
    ID3D11SamplerState* const samplers[]{m_smooth.get(), m_tiled.get()};
    Context()->CSSetShader(shader.get(), nullptr, 0);
    Context()->CSSetConstantBuffers(0, 1, &constants);
    Context()->CSSetSamplers(0, 2, samplers);
    Context()->CSSetShaderResources(0, static_cast<UINT>(inputs.size()), inputs.begin());
    Context()->CSSetUnorderedAccessViews(0, static_cast<UINT>(outputs.size()), outputs.begin(), nullptr);
    Context()->Dispatch((size.width + GroupSize - 1) / GroupSize, (size.height + GroupSize - 1) / GroupSize,
                        1);
    // Otherwise the next stage could not read what this one has written.
    ID3D11ShaderResourceView* const noInputs[MostInputs]{};
    ID3D11UnorderedAccessView* const noOutputs[MostOutputs]{};
    Context()->CSSetShaderResources(0, MostInputs, noInputs);
    Context()->CSSetUnorderedAccessViews(0, MostOutputs, noOutputs, nullptr);
}

void FrameGraph::Paint(ID3D11RenderTargetView* target, PictureSize size, ID3D11PixelShader* shader,
                       ID3D11ShaderResourceView* input)
{
    const CD3D11_VIEWPORT view{0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height)};
    ID3D11Buffer* const constants = m_constants.get();
    Context()->OMSetRenderTargets(1, &target, nullptr);
    Context()->RSSetViewports(1, &view);
    Context()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Context()->VSSetShader(m_cover.get(), nullptr, 0);
    Context()->PSSetShader(shader, nullptr, 0);
    Context()->PSSetConstantBuffers(0, 1, &constants);
    Context()->PSSetShaderResources(1, 1, &input);
    Context()->Draw(3, 0);
    ID3D11ShaderResourceView* const noInput = nullptr;
    Context()->PSSetShaderResources(1, 1, &noInput);
    Context()->OMSetRenderTargets(0, nullptr, nullptr);
}

void FrameGraph::AddParticles(const PictureTexture& target, UINT count, ID3D11VertexShader* corners,
                              ID3D11PixelShader* shader, ID3D11ShaderResourceView* input)
{
    const CD3D11_VIEWPORT view{0.0f, 0.0f, static_cast<float>(target.size.width),
                               static_cast<float>(target.size.height)};
    ID3D11Buffer* const constants = m_constants.get();
    ID3D11RenderTargetView* const light = target.target.get();
    Context()->OMSetRenderTargets(1, &light, nullptr);
    Context()->OMSetBlendState(m_adding.get(), nullptr, ~0u);
    Context()->RSSetViewports(1, &view);
    Context()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    Context()->RSSetState(m_bothSides.get());
    Context()->VSSetShader(corners, nullptr, 0);
    Context()->VSSetConstantBuffers(0, 1, &constants);
    Context()->VSSetShaderResources(0, 1, &input);
    Context()->PSSetShader(shader, nullptr, 0);
    Context()->DrawInstanced(4, count, 0, 0);
    ID3D11ShaderResourceView* const noInput = nullptr;
    Context()->VSSetShaderResources(0, 1, &noInput);
    Context()->RSSetState(nullptr);
    Context()->OMSetBlendState(nullptr, nullptr, ~0u);
    Context()->OMSetRenderTargets(0, nullptr, nullptr);
}

void FrameGraph::FillNoise()
{
    constexpr UINT Size = 128;
    constexpr UINT GroupSize = 4;
    const CD3D11_TEXTURE3D_DESC description{DXGI_FORMAT_R16G16B16A16_FLOAT,
                                            Size,
                                            Size,
                                            Size,
                                            1,
                                            D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS};
    wil::com_ptr<ID3D11Texture3D> volume;
    THROW_IF_FAILED(Device()->CreateTexture3D(&description, nullptr, volume.put()));
    THROW_IF_FAILED(Device()->CreateShaderResourceView(volume.get(), nullptr, m_noise.put()));
    wil::com_ptr<ID3D11UnorderedAccessView> output;
    THROW_IF_FAILED(Device()->CreateUnorderedAccessView(volume.get(), nullptr, output.put()));
    const ComputeShader shader = Load(NoiseFieldCode);
    ID3D11UnorderedAccessView* outputs[]{output.get()};
    Context()->CSSetShader(shader.get(), nullptr, 0);
    Context()->CSSetUnorderedAccessViews(0, 1, outputs, nullptr);
    Context()->Dispatch(Size / GroupSize, Size / GroupSize, Size / GroupSize);
    outputs[0] = nullptr;
    Context()->CSSetUnorderedAccessViews(0, 1, outputs, nullptr);
}

} // namespace mirrie
