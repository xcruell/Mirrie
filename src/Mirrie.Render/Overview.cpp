#include "Overview.h"

#include <algorithm>

#include <wincodec.h>
#include <wil/com.h>
#include <wil/result.h>

namespace mirrie
{

namespace
{

constexpr int Gap = 6;
constexpr int BandHeight = 44;
constexpr int BandCount = 6;
constexpr uint32_t Background = 0xFF1A1410;

} // namespace

Overview::Overview(PictureSize picture, UINT columns, UINT rows)
    : m_picture{picture}, m_size{columns * (picture.width + Gap) + Gap,
                                 rows * (picture.height + Gap) + Gap + BandCount * (BandHeight + Gap)},
      m_pixels(size_t{m_size.width} * m_size.height, Background)
{
}

void Overview::Place(UINT column, UINT row, const std::vector<uint32_t>& pixels)
{
    const size_t left = Gap + column * (m_picture.width + Gap);
    const size_t top = Gap + row * (m_picture.height + Gap);
    for (size_t line = 0; line < m_picture.height; ++line)
    {
        std::copy_n(pixels.begin() + static_cast<ptrdiff_t>(line * m_picture.width), m_picture.width,
                    m_pixels.begin() + static_cast<ptrdiff_t>((top + line) * m_size.width + left));
    }
}

void Overview::Fill(int left, int top, int right, int bottom, uint32_t color)
{
    for (int line = std::max(top, 0); line < std::min(bottom, static_cast<int>(m_size.height)); ++line)
    {
        for (int column = std::max(left, 0); column < std::min(right, static_cast<int>(m_size.width));
             ++column)
        {
            m_pixels[static_cast<size_t>(line) * m_size.width + static_cast<size_t>(column)] = color;
        }
    }
}

void Overview::DrawMusic(const SongAnalysis& song, double seconds, const std::vector<double>& marks)
{
    struct Band
    {
        float MusicFeatures::* value;
        uint32_t color;
    };
    constexpr Band Bands[BandCount]{
        {&MusicFeatures::loudness, 0xFFF5B95C},  {&MusicFeatures::bass, 0xFFF06B7A},
        {&MusicFeatures::lowOnset, 0xFF5C7CFF},  {&MusicFeatures::midOnset, 0xFF6AC9FF},
        {&MusicFeatures::highOnset, 0xFFCFE65C}, {&MusicFeatures::intensity, 0xFFC4F77C}};
    const int width = static_cast<int>(m_size.width) - 2 * Gap;
    const int start = static_cast<int>(m_size.height) - BandCount * (BandHeight + Gap);
    for (int column = 0; column < width; ++column)
    {
        const double time = seconds * column / width;
        for (int band = 0; band < BandCount; ++band)
        {
            // The highest value within the column, otherwise short strokes would be lost.
            float value = 0;
            for (double moment = time; moment < time + seconds / width; moment += 1.0 / FeaturesPerSecond)
            {
                value = std::max(value, song.At(moment).*Bands[band].value);
            }
            const int bottom = start + band * (BandHeight + Gap) + BandHeight;
            Fill(Gap + column, bottom - static_cast<int>(value * BandHeight), Gap + column + 1, bottom,
                 Bands[band].color);
        }
    }
    const auto mark = [&](double time, uint32_t color) {
        const int column = Gap + static_cast<int>(time / seconds * width);
        Fill(column, start - Gap, column + 2, static_cast<int>(m_size.height), color);
    };
    std::ranges::for_each(marks, [&](double time) { mark(time, 0xFF606060); });
    std::ranges::for_each(song.Drops(), [&](double time) { mark(time, 0xFFFFFFFF); });
}

void Overview::Save(const std::filesystem::path& file) const
{
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    wil::com_ptr<IWICStream> stream;
    THROW_IF_FAILED(factory->CreateStream(stream.put()));
    THROW_IF_FAILED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE));
    wil::com_ptr<IWICBitmapEncoder> encoder;
    THROW_IF_FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()));
    THROW_IF_FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));
    wil::com_ptr<IWICBitmapFrameEncode> frame;
    THROW_IF_FAILED(encoder->CreateNewFrame(frame.put(), nullptr));
    THROW_IF_FAILED(frame->Initialize(nullptr));
    THROW_IF_FAILED(frame->SetSize(m_size.width, m_size.height));
    std::vector<BYTE> bytes;
    bytes.reserve(m_pixels.size() * 3);
    for (const uint32_t pixel : m_pixels)
    {
        bytes.insert(bytes.end(), {static_cast<BYTE>(pixel >> 16), static_cast<BYTE>(pixel >> 8),
                                   static_cast<BYTE>(pixel)});
    }
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    THROW_IF_FAILED(frame->SetPixelFormat(&format));
    THROW_IF_FAILED(
        frame->WritePixels(m_size.height, m_size.width * 3, static_cast<UINT>(bytes.size()), bytes.data()));
    THROW_IF_FAILED(frame->Commit());
    THROW_IF_FAILED(encoder->Commit());
}

} // namespace mirrie
