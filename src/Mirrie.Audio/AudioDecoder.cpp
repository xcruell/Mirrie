#include "AudioDecoder.h"

#include <algorithm>

#include "LibrarySource.h"
#include "WindowsSource.h"

namespace mirrie
{

AudioDecoder::AudioDecoder(std::unique_ptr<SampleSource> source, int frameRate)
    : m_source{std::move(source)}, m_length{m_source->Length()}
{
    if (m_source->FrameRate() != frameRate)
    {
        constexpr size_t FramesAtOnce = 1024;
        m_resampler.emplace(m_source->FrameRate(), frameRate);
        m_length = m_resampler->LengthOf(m_length);
        m_piece.resize(FramesAtOnce * 2);
    }
}

slipway::Result<AudioDecoder> AudioDecoder::Open(const std::filesystem::path& file, int frameRate)
{
    slipway::Result<std::unique_ptr<SampleSource>> own = OpenWithLibrary(file);
    if (!own.HasValue())
    {
        return own.Error();
    }
    std::unique_ptr<SampleSource> source = std::move(own).Value();
    if (!source)
    {
        slipway::Result<std::unique_ptr<SampleSource>> byWindows = WindowsSource::Open(file, frameRate);
        if (!byWindows.HasValue())
        {
            return byWindows.Error();
        }
        source = std::move(byWindows).Value();
    }
    return AudioDecoder{std::move(source), frameRate};
}

slipway::Result<size_t> AudioDecoder::Read(std::span<float> samples)
{
    if (!m_resampler)
    {
        return m_source->Read(samples);
    }
    size_t filled = 0;
    while (true)
    {
        filled += m_resampler->Take(samples.subspan(filled));
        if (filled == samples.size() || m_isSourceEmpty)
        {
            return filled;
        }
        const slipway::Result<size_t> read = m_source->Read(m_piece);
        if (!read.HasValue())
        {
            return read.Error();
        }
        m_resampler->Add(std::span{m_piece}.first(read.Value()));
        if (read.Value() < m_piece.size())
        {
            m_isSourceEmpty = true;
            m_resampler->Finish();
        }
    }
}

std::optional<slipway::FileError> AudioDecoder::JumpTo(int64_t frame)
{
    int64_t place = std::clamp<int64_t>(frame, 0, m_length);
    if (m_resampler)
    {
        place = std::min(m_resampler->StartAt(place), m_source->Length());
        m_isSourceEmpty = false;
    }
    return m_source->JumpTo(place);
}

int64_t AudioDecoder::Length() const noexcept
{
    return m_length;
}

} // namespace mirrie
