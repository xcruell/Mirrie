#pragma once

#include <array>
#include <span>

#include "Analysis/MusicFeatures.h"
#include "FlashGuard.h"
#include "FrameGraph.h"
#include "PictureSource.h"
#include "Styles/StageValues.h"
#include "Styles/StyleCatalog.h"
#include "VideoFrames.h"

namespace mirrie
{

// Draws the pictures. Knows neither a window nor a clock nor a sound device: it gets the music and the time,
// so the same calls always lead to the same pictures. Belongs to one thread.
class VisualRenderer
{
public:
    explicit VisualRenderer(GraphicsDevice graphics);

    // Of the picture that the stages work on. What is there stays, only finer or coarser.
    void SetSize(PictureSize size);
    void SetGuarded(bool isGuarded) noexcept;
    // How much of the finished picture can be seen, from 0 to 1.
    void SetLight(float light) noexcept;
    // What StageValues::cover lets through. BGRA, without gaps between the rows. Without pixels there is
    // none.
    void SetCover(PictureSize size, std::span<const uint8_t> pixels);

    // Material for styles that take images apart, all of the same size. Pixels as above, one image after the
    // other.
    void SetImages(PictureSize size, std::span<const uint8_t> pixels);

    // Develops the picture by one step, 1 / StepsPerSecond. Another style takes over what the last one has
    // left.
    void Step(StyleId style, const StageValues& values, const MusicFeatures& music);
    // Shows the picture on the way from the step before to the last one, where stepShare is 1. between are
    // the values of the last step, as StyleRules::Between has them for that share. seconds have passed since
    // the last call. The size is the one of the target. Without a target, it is only there to be filmed.
    void Show(ID3D11RenderTargetView* target, PictureSize size, const StageValues& between, float stepShare,
              float seconds);
    // Turns what was shown last into this frame of a video.
    void Film(VideoFrames& video, int64_t number);

    // Everything that the next picture builds on, apart from the images and the cover. The size has to be the
    // same as before.
    void Carry(StateCarrier& carrier);

private:
    static constexpr size_t GlowLevels = 6;

    void CreateGlow(PictureSize size);
    [[nodiscard]] const PictureTexture& Shown() const noexcept;
    void RememberSound(const MusicFeatures& music);
    [[nodiscard]] SourceInputs Inputs() const noexcept;
    // Mixes the source into the picture of the step before.
    void Develop(const PictureTexture& picture, const PictureTexture& moved);
    void MoveParticles();
    void DrawParticles();
    void Glow();

    FrameGraph m_graph;
    ComputeShader m_tear;
    ComputeShader m_feedback;
    ComputeShader m_particleStep;
    ComputeShader m_glowDown;
    ComputeShader m_glowUp;
    ComputeShader m_lightRays;
    ComputeShader m_adapt;
    ComputeShader m_finish;
    wil::com_ptr<ID3D11VertexShader> m_particleVertex;
    wil::com_ptr<ID3D11PixelShader> m_particlePixel;
    wil::com_ptr<ID3D11PixelShader> m_presentPixel;
    FrameConstants m_constants;
    StyleId m_style{};
    std::unique_ptr<PictureSource> m_source;

    PictureTexture m_fresh;
    PictureTexture m_motion;
    PictureTexture m_moved;
    PicturePair m_picture;
    PicturePair m_tears;
    wil::com_ptr<ID3D11Texture2D> m_soundHistory;
    wil::com_ptr<ID3D11ShaderResourceView> m_soundInput;
    wil::com_ptr<ID3D11Texture2D> m_toneHistory;
    wil::com_ptr<ID3D11ShaderResourceView> m_toneInput;
    // Null without one.
    wil::com_ptr<ID3D11ShaderResourceView> m_cover;
    wil::com_ptr<ID3D11ShaderResourceView> m_images;
    std::array<PictureTexture, GlowLevels> m_glowDowns;
    std::array<PictureTexture, GlowLevels - 1> m_glowUps;
    PictureTexture m_rays;
    PictureTexture m_sparks;
    // Pictures between two steps, which nothing builds on.
    PictureTexture m_between;
    PictureTexture m_movedBetween;
    wil::com_ptr<ID3D11ShaderResourceView> m_particles;
    wil::com_ptr<ID3D11UnorderedAccessView> m_particlesOutput;
    wil::com_ptr<ID3D11ShaderResourceView> m_brightness;
    wil::com_ptr<ID3D11UnorderedAccessView> m_brightnessOutput;
    PictureTexture m_wanted;
    FlashGuard m_guard;
};

} // namespace mirrie
