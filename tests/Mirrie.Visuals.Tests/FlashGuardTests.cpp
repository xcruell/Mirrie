#include <CppUnitTest.h>

#include <cmath>
#include <format>
#include <functional>
#include <random>

#include <DirectXPackedVector.h>
#include <wil/result.h>

#include "FlashCheck.h"
#include "FlashGuard.h"
#include "Styles/StageValues.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

constexpr PictureSize Size{160, 96};

struct Light
{
    float red;
    float green;
    float blue;
};

constexpr Light White{1, 1, 1};
constexpr Light Black{0, 0, 0};
constexpr Light Red{1, 0, 0};

// x and y from 0 to 1, time in seconds.
using Film = std::function<Light(float x, float y, double time)>;

uint32_t ScreenValue(float light)
{
    const float value = std::clamp(light, 0.0f, 1.0f);
    return static_cast<uint32_t>(std::lround(
        (value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1 / 2.4f) - 0.055f) * 255));
}

class Projector
{
public:
    explicit Projector(bool isGuarded, double picturesPerSecond = 60)
        : m_graphics{GraphicsDevice::Create()}, m_graph{m_graphics}, m_guard{m_graph},
          m_check{Size, picturesPerSecond}, m_picturesPerSecond{picturesPerSecond},
          m_wanted{PictureTexture::Create(m_graphics.device.get(), Size, DXGI_FORMAT_R16G16B16A16_FLOAT)}
    {
        m_constants.isGuarded = isGuarded ? 1 : 0;
        m_constants.shownSize = {static_cast<float>(Size.width), static_cast<float>(Size.height)};
        m_constants.shownSeconds = static_cast<float>(1 / picturesPerSecond);
        CD3D11_TEXTURE2D_DESC description{
            DXGI_FORMAT_R16G16B16A16_FLOAT, Size.width, Size.height, 1, 1, 0, D3D11_USAGE_STAGING,
            D3D11_CPU_ACCESS_READ};
        THROW_IF_FAILED(m_graphics.device->CreateTexture2D(&description, nullptr, m_copy.put()));
    }

    void Play(const Film& film, double seconds)
    {
        using DirectX::PackedVector::XMConvertFloatToHalf;
        std::vector<std::array<uint16_t, 4>> pixels(size_t{Size.width} * Size.height);
        for (int number = 0; number < seconds * m_picturesPerSecond; ++number)
        {
            for (size_t index = 0; index < pixels.size(); ++index)
            {
                const Light light =
                    film((index % Size.width + 0.5f) / Size.width, (index / Size.width + 0.5f) / Size.height,
                         number / m_picturesPerSecond);
                pixels[index] = {XMConvertFloatToHalf(light.red), XMConvertFloatToHalf(light.green),
                                 XMConvertFloatToHalf(light.blue), XMConvertFloatToHalf(1)};
            }
            m_graphics.context->UpdateSubresource(m_wanted.texture.get(), 0, nullptr, pixels.data(),
                                                  Size.width * sizeof(pixels[0]), 0);
            m_graph.SetConstants(m_constants);
            m_guard.Run(m_graph, m_wanted);
            m_check.Add(Read());
        }
    }

    // The average light of the last picture.
    [[nodiscard]] const std::vector<float>& Lights() const noexcept
    {
        return m_lights;
    }
    // The light at a place of the last picture.
    [[nodiscard]] float LightAt(UINT x, UINT y) const
    {
        return m_last[static_cast<size_t>(y) * Size.width + x];
    }
    [[nodiscard]] double WorstShare() const noexcept
    {
        return m_check.WorstShare();
    }

private:
    std::vector<uint32_t> Read()
    {
        using DirectX::PackedVector::XMConvertHalfToFloat;
        m_graphics.context->CopyResource(m_copy.get(), m_guard.Shown().texture.get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        THROW_IF_FAILED(m_graphics.context->Map(m_copy.get(), 0, D3D11_MAP_READ, 0, &mapped));
        const auto unmap = wil::scope_exit([&] { m_graphics.context->Unmap(m_copy.get(), 0); });
        std::vector<uint32_t> picture;
        double sum = 0;
        m_last.clear();
        for (UINT y = 0; y < Size.height; ++y)
        {
            const auto* const line = reinterpret_cast<const uint16_t*>(
                static_cast<const std::byte*>(mapped.pData) + size_t{y} * mapped.RowPitch);
            for (UINT x = 0; x < Size.width; ++x)
            {
                const float red = XMConvertHalfToFloat(line[x * 4]);
                const float green = XMConvertHalfToFloat(line[x * 4 + 1]);
                const float blue = XMConvertHalfToFloat(line[x * 4 + 2]);
                picture.push_back(ScreenValue(red) | ScreenValue(green) << 8 | ScreenValue(blue) << 16);
                m_last.push_back(0.2126f * red + 0.7152f * green + 0.0722f * blue);
                sum += m_last.back();
            }
        }
        m_lights.push_back(static_cast<float>(sum / (Size.width * Size.height)));
        return picture;
    }

    GraphicsDevice m_graphics;
    FrameGraph m_graph;
    FlashGuard m_guard;
    FlashCheck m_check;
    double m_picturesPerSecond;
    PictureTexture m_wanted;
    wil::com_ptr<ID3D11Texture2D> m_copy;
    FrameConstants m_constants;
    std::vector<float> m_lights;
    std::vector<float> m_last;
};

Film Strobe(double flashesPerSecond, Light bright, Light dark)
{
    return [=](float, float, double time) {
        return std::fmod(time * flashesPerSecond, 1) < 0.5 ? bright : dark;
    };
}

void ExpectSafe(const Film& film, const wchar_t* name, double picturesPerSecond = 60)
{
    Projector projector{true, picturesPerSecond};
    projector.Play(film, 5);
    Assert::IsTrue(projector.WorstShare() <= 0.25,
                   std::format(L"{}: {:.2f}", name, projector.WorstShare()).c_str());
}

} // namespace

TEST_CLASS(FlashGuardTests)
{
public:
    TEST_METHOD(CheckFindsFlashesWithoutTheGuard)
    {
        Projector light{false};
        light.Play(Strobe(8, White, Black), 2);
        Assert::AreEqual(1.0, light.WorstShare(), 0.01);
        Projector red{false};
        red.Play(Strobe(8, Red, Black), 2);
        Assert::AreEqual(1.0, red.WorstShare(), 0.01);
        Projector slow{false};
        slow.Play(Strobe(2.5, White, Black), 4);
        Assert::AreEqual(0.0, slow.WorstShare(), 0.01);
    }

    TEST_METHOD(WhiteStrobesStayWithinTheLimit)
    {
        for (const double speed : {4.0, 7.0, 13.0, 30.0})
        {
            ExpectSafe(Strobe(speed, White, Black), std::format(L"{} a second", speed).c_str());
        }
    }

    TEST_METHOD(RedStrobesStayWithinTheLimit)
    {
        for (const double speed : {4.0, 7.0, 13.0, 30.0})
        {
            ExpectSafe(Strobe(speed, Red, Black), std::format(L"{} a second", speed).c_str());
        }
        ExpectSafe(Strobe(12, Red, {0, 0.3f, 1}), L"Red and blue");
    }

    TEST_METHOD(WeakStrobesStayWithinTheLimit)
    {
        for (const double speed : {4.0, 7.0, 13.0, 30.0})
        {
            ExpectSafe(Strobe(speed, {0.5f, 0.5f, 0.5f}, {0.3f, 0.3f, 0.3f}),
                       std::format(L"{} a second", speed).c_str());
        }
    }

    TEST_METHOD(ScreensOfAnySpeedStayWithinTheLimit)
    {
        ExpectSafe(Strobe(20, White, Black), L"Fast screen", 144);
        ExpectSafe(Strobe(7, White, Black), L"Slow screen", 30);
    }

    TEST_METHOD(MovingFlashesStayWithinTheLimit)
    {
        ExpectSafe(
            [](float x, float, double time) { return std::fmod(x * 4 + time * 6, 1) < 0.5 ? White : Black; },
            L"Bars");
        ExpectSafe(
            [](float x, float y, double time) {
                const auto block = static_cast<uint32_t>(x * 8) + static_cast<uint32_t>(y * 5) * 8;
                std::minstd_rand random{block * 977 + static_cast<uint32_t>(time * 20) * 131 + 7};
                random.discard(3);
                return random() % 2 == 0 ? White : Black;
            },
            L"Blocks");
        ExpectSafe(
            [](float x, float y, double time) {
                const bool isInside =
                    std::hypot(x - 0.5f - 0.2f * std::sin(static_cast<float>(time)), y - 0.5f) < 0.2f;
                return isInside && std::fmod(time * 10, 1) < 0.5 ? White : Light{0.02f, 0.05f, 0.1f};
            },
            L"Spot");
    }

    // The light goes, the shapes stay: no blur, and nothing from the picture before.
    TEST_METHOD(FlashingPicturesStaySharp)
    {
        Projector projector{true};
        projector.Play(
            [](float x, float, double time) {
                const float line = std::fmod(x * 20, 1) < 0.5 ? 0.9f : 0.3f;
                const float light = std::fmod(time * 10, 1) < 0.5 ? line : line * 0.2f;
                return Light{light, light, light};
            },
            3);
        for (UINT x = 0; x + 8 < Size.width; x += 8)
        {
            const float bright = projector.LightAt(x + 1, Size.height / 2);
            const float dark = projector.LightAt(x + 5, Size.height / 2);
            Assert::AreEqual(3.0f, bright / dark, 0.4f);
        }
    }

    // The guard must not freeze or darken what is harmless.
    TEST_METHOD(CalmPicturesStayAsTheyAre)
    {
        Projector projector{true};
        projector.Play(
            [](float, float, double time) {
                const float light = 0.4f + 0.3f * std::sin(static_cast<float>(time) * 3);
                return Light{light, light, light};
            },
            5);
        for (size_t number = 0; number < projector.Lights().size(); ++number)
        {
            Assert::AreEqual(0.4f + 0.3f * std::sin(static_cast<float>(number) / 60 * 3),
                             projector.Lights()[number], 0.01f);
        }
    }

    TEST_METHOD(SmallSparksMayGlitter)
    {
        Projector projector{true};
        projector.Play(
            [](float x, float y, double time) {
                const bool isSpark = std::fmod(x * 6, 1) < 0.1f && std::fmod(y * 3, 1) < 0.08f;
                return isSpark && std::fmod(time * 10, 1) < 0.5 ? White : Black;
            },
            2);
        const auto& lights = projector.Lights();
        const auto [low, high] = std::minmax_element(lights.end() - 30, lights.end());
        Assert::IsTrue(*high - *low > 0.007f);
    }

    // Behind a flashing light, the movement goes on.
    TEST_METHOD(ThePictureNeverFreezes)
    {
        Projector projector{true};
        projector.Play(
            [](float, float, double time) {
                const float base = time < 2.5 ? 0.6f : 0.1f;
                const float flash = std::fmod(time * 10, 1) < 0.5 ? 0.3f : 0.0f;
                return Light{base + flash, base + flash, base + flash};
            },
            5);
        Assert::IsTrue(projector.Lights()[140] > 0.5f, std::to_wstring(projector.Lights()[140]).c_str());
        Assert::IsTrue(projector.Lights().back() < 0.45f, std::to_wstring(projector.Lights().back()).c_str());
    }
};

} // namespace mirrie::tests
