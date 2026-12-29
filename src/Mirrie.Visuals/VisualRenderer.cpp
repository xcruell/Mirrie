#include "VisualRenderer.h"

#include <algorithm>
#include <vector>

#include <wil/result.h>

#include "Adapt.h"
#include "Feedback.h"
#include "Finish.h"
#include "GlowDown.h"
#include "GlowUp.h"
#include "LightRays.h"
#include "ParticlePixel.h"
#include "ParticleStep.h"
#include "ParticleVertex.h"
#include "PresentPixel.h"
#include "RendererState.h"
#include "Tears.h"

namespace mirrie
{

namespace
{

constexpr DXGI_FORMAT LightFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr DXGI_FORMAT MotionFormat = DXGI_FORMAT_R16G16_FLOAT;
// How many steps back the sound can still be seen.
constexpr UINT RememberedSteps = 512;
constexpr UINT TearRows = 144;
// As in Particles.hlsli.
constexpr PictureSize ParticleGrid{256, 128};
constexpr UINT ParticleBytes = 8 * sizeof(float);

} // namespace

VisualRenderer::VisualRenderer(GraphicsDevice graphics)
    : m_graph{std::move(graphics)}, m_tear{m_graph.Load(TearsCode)}, m_feedback{m_graph.Load(FeedbackCode)},
      m_particleStep{m_graph.Load(ParticleStepCode)}, m_glowDown{m_graph.Load(GlowDownCode)},
      m_glowUp{m_graph.Load(GlowUpCode)}, m_lightRays{m_graph.Load(LightRaysCode)},
      m_adapt{m_graph.Load(AdaptCode)}, m_finish{m_graph.Load(FinishCode)}, m_guard{m_graph}
{
    ID3D11Device* const device = m_graph.Device();
    THROW_IF_FAILED(
        device->CreatePixelShader(PresentPixelCode, sizeof(PresentPixelCode), nullptr, m_presentPixel.put()));
    THROW_IF_FAILED(device->CreateVertexShader(ParticleVertexCode, sizeof(ParticleVertexCode), nullptr,
                                               m_particleVertex.put()));
    THROW_IF_FAILED(device->CreatePixelShader(ParticlePixelCode, sizeof(ParticlePixelCode), nullptr,
                                              m_particlePixel.put()));

    const auto createHistory = [&](DXGI_FORMAT format, UINT values, UINT bytes, auto& texture, auto& input) {
        const std::vector<std::byte> silence(size_t{values} * bytes * RememberedSteps);
        const CD3D11_TEXTURE2D_DESC history{format, values, RememberedSteps,
                                            1,      1,      D3D11_BIND_SHADER_RESOURCE};
        const D3D11_SUBRESOURCE_DATA start{.pSysMem = silence.data(), .SysMemPitch = values * bytes};
        THROW_IF_FAILED(device->CreateTexture2D(&history, &start, texture.put()));
        THROW_IF_FAILED(device->CreateShaderResourceView(texture.get(), nullptr, input.put()));
    };
    createHistory(DXGI_FORMAT_R32_FLOAT, SpectrumBands, sizeof(float), m_soundHistory, m_soundInput);
    createHistory(DXGI_FORMAT_R8_UNORM, FineTones, 1, m_toneHistory, m_toneInput);

    const auto createValues = [&](UINT count, UINT bytes, auto& input, auto& output) {
        const CD3D11_BUFFER_DESC description{count * bytes,
                                             D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS,
                                             D3D11_USAGE_DEFAULT,
                                             0,
                                             D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,
                                             bytes};
        const std::vector<std::byte> zeros(size_t{count} * bytes);
        const D3D11_SUBRESOURCE_DATA content{.pSysMem = zeros.data()};
        wil::com_ptr<ID3D11Buffer> buffer;
        THROW_IF_FAILED(device->CreateBuffer(&description, &content, buffer.put()));
        THROW_IF_FAILED(device->CreateShaderResourceView(buffer.get(), nullptr, input.put()));
        THROW_IF_FAILED(device->CreateUnorderedAccessView(buffer.get(), nullptr, output.put()));
    };
    createValues(1, sizeof(float), m_brightness, m_brightnessOutput);
    createValues(ParticleGrid.width * ParticleGrid.height, ParticleBytes, m_particles, m_particlesOutput);
}

void VisualRenderer::SetSize(PictureSize size)
{
    if (m_fresh.size == size)
    {
        return;
    }
    ID3D11Device* const device = m_graph.Device();
    m_fresh = PictureTexture::Create(device, size, LightFormat);
    m_motion = PictureTexture::Create(device, size, MotionFormat);
    m_moved = PictureTexture::Create(device, size, MotionFormat);
    m_between = PictureTexture::Create(device, size, LightFormat);
    m_movedBetween = PictureTexture::Create(device, size, MotionFormat);
    m_sparks = PictureTexture::Create(device, size, LightFormat);
    m_constants.size = {static_cast<float>(size.width), static_cast<float>(size.height)};
    CreateGlow(size);
}

void VisualRenderer::CreateGlow(PictureSize size)
{
    const auto smaller = [&size] {
        size = {std::max(size.width / 2, 1u), std::max(size.height / 2, 1u)};
        return size;
    };
    for (size_t level = 0; level < GlowLevels; ++level)
    {
        m_glowDowns[level] = PictureTexture::Create(m_graph.Device(), smaller(), LightFormat);
    }
    m_rays = PictureTexture::Create(m_graph.Device(), m_glowDowns[1].size, LightFormat);
    for (size_t level = 0; level < m_glowUps.size(); ++level)
    {
        m_glowUps[level] = PictureTexture::Create(m_graph.Device(), m_glowDowns[level].size, LightFormat);
    }
}

void VisualRenderer::SetGuarded(bool isGuarded) noexcept
{
    m_constants.isGuarded = isGuarded ? 1 : 0;
}

void VisualRenderer::SetLight(float light) noexcept
{
    m_constants.light = light;
}

void VisualRenderer::SetCover(PictureSize size, std::span<const uint8_t> pixels)
{
    m_cover.reset();
    if (pixels.empty())
    {
        return;
    }
    constexpr UINT BytesPerPixel = 4;
    THROW_HR_IF(E_INVALIDARG, pixels.size() != size_t{size.width} * size.height * BytesPerPixel);
    const CD3D11_TEXTURE2D_DESC description{
        DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, size.width,           size.height, 1, 1,
        D3D11_BIND_SHADER_RESOURCE,      D3D11_USAGE_IMMUTABLE};
    const D3D11_SUBRESOURCE_DATA content{.pSysMem = pixels.data(), .SysMemPitch = size.width * BytesPerPixel};
    wil::com_ptr<ID3D11Texture2D> cover;
    THROW_IF_FAILED(m_graph.Device()->CreateTexture2D(&description, &content, cover.put()));
    THROW_IF_FAILED(m_graph.Device()->CreateShaderResourceView(cover.get(), nullptr, m_cover.put()));
}

void VisualRenderer::SetImages(PictureSize size, std::span<const uint8_t> pixels)
{
    m_images.reset();
    if (pixels.empty())
    {
        return;
    }
    constexpr UINT BytesPerPixel = 4;
    const size_t bytes = size_t{size.width} * size.height * BytesPerPixel;
    THROW_HR_IF(E_INVALIDARG, pixels.size() % bytes != 0);
    const auto count = static_cast<UINT>(pixels.size() / bytes);
    // With all smaller versions of each, so that shaders can see the large shapes alone.
    const CD3D11_TEXTURE2D_DESC description{DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,
                                            size.width,
                                            size.height,
                                            count,
                                            0,
                                            D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET,
                                            D3D11_USAGE_DEFAULT,
                                            0,
                                            1,
                                            0,
                                            D3D11_RESOURCE_MISC_GENERATE_MIPS};
    wil::com_ptr<ID3D11Texture2D> images;
    THROW_IF_FAILED(m_graph.Device()->CreateTexture2D(&description, nullptr, images.put()));
    D3D11_TEXTURE2D_DESC created;
    images->GetDesc(&created);
    for (UINT index = 0; index < count; ++index)
    {
        m_graph.Context()->UpdateSubresource(images.get(), D3D11CalcSubresource(0, index, created.MipLevels),
                                             nullptr, pixels.data() + index * bytes,
                                             size.width * BytesPerPixel, 0);
    }
    const CD3D11_SHADER_RESOURCE_VIEW_DESC view{D3D11_SRV_DIMENSION_TEXTURE2DARRAY, created.Format};
    THROW_IF_FAILED(m_graph.Device()->CreateShaderResourceView(images.get(), &view, m_images.put()));
    m_graph.Context()->GenerateMips(m_images.get());
}

SourceInputs VisualRenderer::Inputs() const noexcept
{
    return {.bands = m_soundInput.get(), .tones = m_toneInput.get(), .images = m_images.get()};
}

void VisualRenderer::RememberSound(const MusicFeatures& music)
{
    const UINT line = m_constants.step % RememberedSteps;
    const auto remember = [&](ID3D11Texture2D* history, UINT count, const void* values, UINT bytes) {
        const D3D11_BOX box{0, line, 0, count, line + 1, 1};
        m_graph.Context()->UpdateSubresource(history, 0, &box, values, bytes, 0);
    };
    remember(m_soundHistory.get(), SpectrumBands, music.spectrum.data(), sizeof(music.spectrum));
    remember(m_toneHistory.get(), FineTones, music.tones.data(), sizeof(music.tones));
}

void VisualRenderer::Step(StyleId style, const StageValues& values, const MusicFeatures& music)
{
    ++m_constants.step;
    m_constants.time = static_cast<float>(m_constants.step) / StepsPerSecond;
    m_constants.stages = values;
    m_constants.stepShare = 1;
    m_graph.SetConstants(m_constants);
    RememberSound(music);

    m_picture.Swap();
    m_picture.Resize(m_graph.Device(), m_fresh.size, LightFormat);
    m_tears.Swap();
    const UINT columns = std::max(TearRows * m_fresh.size.width / m_fresh.size.height, 1u);
    m_tears.Resize(m_graph.Device(), {columns, TearRows}, LightFormat);

    if (!m_source || style != m_style)
    {
        m_source = PictureSource::Create(style, m_graph);
        m_style = style;
    }
    m_source->Step(m_graph, m_picture.Before().input.get());
    m_source->Draw(m_graph, Inputs(), m_fresh, m_motion);
    m_graph.Run(m_tear, {m_graph.Noise(), nullptr, m_motion.input.get(), m_tears.Before().input.get()},
                {m_tears.Present().output.get()}, m_tears.Present().size);
    Develop(m_picture.Present(), m_moved);
    MoveParticles();
    Glow();
}

void VisualRenderer::Develop(const PictureTexture& picture, const PictureTexture& moved)
{
    m_graph.Run(m_feedback,
                {m_graph.Noise(), m_fresh.input.get(), m_motion.input.get(), m_tears.Present().input.get(),
                 m_picture.Before().input.get(), m_cover.get()},
                {picture.output.get(), moved.output.get()}, m_fresh.size);
}

void VisualRenderer::MoveParticles()
{
    if (m_constants.stages.particleShare <= 0)
    {
        return;
    }
    m_graph.Run(m_particleStep, {m_graph.Noise(), m_motion.input.get()}, {m_particlesOutput.get()},
                ParticleGrid);
}

void VisualRenderer::DrawParticles()
{
    constexpr FLOAT Black[4]{};
    m_graph.Context()->ClearRenderTargetView(m_sparks.target.get(), Black);
    if (m_constants.stages.particleShare > 0)
    {
        m_graph.AddParticles(m_sparks, ParticleGrid.width * ParticleGrid.height, m_particleVertex.get(),
                             m_particlePixel.get(), m_particles.get());
    }
}

void VisualRenderer::Glow()
{
    const PictureTexture* large = &m_picture.Present();
    for (const PictureTexture& halved : m_glowDowns)
    {
        m_graph.Run(m_glowDown, {large->input.get()}, {halved.output.get()}, halved.size);
        large = &halved;
    }
    m_graph.Run(m_adapt, {large->input.get()}, {m_brightnessOutput.get()}, {1, 1});
    for (size_t level = m_glowUps.size(); level-- > 0;)
    {
        m_graph.Run(m_glowUp, {large->input.get(), m_glowDowns[level].input.get()},
                    {m_glowUps[level].output.get()}, m_glowUps[level].size);
        large = &m_glowUps[level];
    }
    m_graph.Run(m_lightRays, {m_glowDowns[2].input.get()}, {m_rays.output.get()}, m_rays.size);
}

void VisualRenderer::Show(ID3D11RenderTargetView* target, PictureSize size, const StageValues& between,
                          float stepShare, float seconds)
{
    if (m_wanted.size != size)
    {
        m_wanted = PictureTexture::Create(m_graph.Device(), size, LightFormat);
    }
    ++m_constants.shownNumber;
    m_constants.shownSize = {static_cast<float>(size.width), static_cast<float>(size.height)};
    m_constants.stages = between;
    m_constants.time = (static_cast<float>(m_constants.step) - 1 + stepShare) / StepsPerSecond;
    m_constants.stepShare = stepShare;
    m_constants.shownSeconds = seconds;
    m_graph.SetConstants(m_constants);
    const PictureTexture* picture = &m_picture.Present();
    if (constexpr float AlmostThere = 0.99f; stepShare < AlmostThere)
    {
        // Drawn anew instead of moving pieces of the last picture around, which would tear at every edge.
        m_source->Draw(m_graph, Inputs(), m_fresh, m_motion);
        Develop(m_between, m_movedBetween);
        picture = &m_between;
    }
    DrawParticles();
    m_graph.Run(m_finish,
                {picture->input.get(), m_moved.input.get(), m_glowUps[0].input.get(), m_brightness.get(),
                 m_rays.input.get(), m_sparks.input.get()},
                {m_wanted.output.get()}, size);
    if (m_constants.isGuarded != 0)
    {
        m_guard.Run(m_graph, m_wanted);
    }
    if (target)
    {
        m_graph.Paint(target, size, m_presentPixel.get(), Shown().input.get());
    }
}

const PictureTexture& VisualRenderer::Shown() const noexcept
{
    return m_constants.isGuarded != 0 ? m_guard.Shown() : m_wanted;
}

void VisualRenderer::Film(VideoFrames& video, int64_t number)
{
    video.Add(m_graph, Shown(), number);
}

void VisualRenderer::Carry(StateCarrier& carrier)
{
    carrier.Carry(m_constants.step);
    carrier.Carry(m_constants.shownNumber);
    carrier.Carry(m_style);
    bool hasSource = m_source != nullptr;
    carrier.Carry(hasSource);
    if (carrier.IsGiving())
    {
        m_source = hasSource ? PictureSource::Create(m_style, m_graph) : nullptr;
    }
    if (m_source)
    {
        m_source->Carry(carrier);
    }
    m_picture.Carry(carrier, LightFormat);
    m_tears.Carry(carrier, LightFormat);
    carrier.Carry(m_soundHistory.get());
    carrier.Carry(m_toneHistory.get());
    carrier.Carry(m_particles.get());
    carrier.Carry(m_brightness.get());
    m_guard.Carry(carrier);
}

} // namespace mirrie
