#include "WindowsSource.h"

#include <algorithm>

#include <mferror.h>
#include <propvarutil.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/MultiplyDivide.h"

namespace mirrie
{

namespace
{

constexpr int64_t TicksPerSecond = 10'000'000;
constexpr auto AudioStream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

slipway::FileError Describe(HRESULT result, const std::wstring& path)
{
    using slipway::FileErrorKind;
    if (HRESULT_FACILITY(result) != HRESULT_FACILITY(MF_E_INVALIDMEDIATYPE))
    {
        return slipway::FileError::FromHresult(result, path);
    }
    const bool isUnknown = result == MF_E_UNSUPPORTED_BYTESTREAM_TYPE || result == MF_E_INVALIDMEDIATYPE ||
                           result == MF_E_TOPO_CODEC_NOT_FOUND || result == MF_E_UNSUPPORTED_FORMAT ||
                           result == MF_E_INVALIDSTREAMNUMBER;
    return {isUnknown ? FileErrorKind::Unsupported : FileErrorKind::Damaged,
            static_cast<unsigned long>(result), path};
}

} // namespace

WindowsSource::WindowsSource(std::wstring path, int frameRate)
    : m_path{std::move(path)}, m_frameRate{frameRate}
{
}

slipway::Result<std::unique_ptr<SampleSource>> WindowsSource::Open(const std::filesystem::path& file,
                                                                   int frameRate)
{
    std::unique_ptr<WindowsSource> source{new WindowsSource{file.wstring(), frameRate}};
    if (const HRESULT result = source->Connect(); FAILED(result))
    {
        return Describe(result, source->m_path);
    }
    return std::unique_ptr<SampleSource>{std::move(source)};
}

int WindowsSource::FrameRate() const noexcept
{
    return m_frameRate;
}

HRESULT WindowsSource::Connect()
{
    THROW_IF_FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    m_foundation.activate();
    RETURN_IF_FAILED_EXPECTED(MFCreateSourceReaderFromURL(m_path.c_str(), nullptr, m_reader.put()));
    // A cover may be a stream of its own.
    RETURN_IF_FAILED_EXPECTED(
        m_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE));
    RETURN_IF_FAILED_EXPECTED(m_reader->SetStreamSelection(AudioStream, TRUE));
    wil::com_ptr<IMFMediaType> type;
    THROW_IF_FAILED(MFCreateMediaType(type.put()));
    THROW_IF_FAILED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
    THROW_IF_FAILED(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32>(m_frameRate)));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 8));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32>(m_frameRate) * 8));
    RETURN_IF_FAILED_EXPECTED(m_reader->SetCurrentMediaType(AudioStream, nullptr, type.get()));
    wil::unique_prop_variant duration;
    RETURN_IF_FAILED_EXPECTED(m_reader->GetPresentationAttribute(
        static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &duration));
    ULONGLONG ticks = 0;
    RETURN_IF_FAILED_EXPECTED(PropVariantToUInt64(duration, &ticks));
    m_length = slipway::MultiplyDivide(static_cast<int64_t>(ticks), m_frameRate, TicksPerSecond);
    return S_OK;
}

slipway::Result<size_t> WindowsSource::Read(std::span<float> samples)
{
    size_t filled = 0;
    while (filled < samples.size())
    {
        if (m_waitingStart == m_waiting.size())
        {
            const slipway::Result<bool> more = ReadMore();
            if (!more.HasValue())
            {
                return more.Error();
            }
            if (!more.Value())
            {
                break;
            }
            continue;
        }
        const size_t count = std::min(samples.size() - filled, m_waiting.size() - m_waitingStart);
        std::copy_n(m_waiting.begin() + static_cast<ptrdiff_t>(m_waitingStart), count,
                    samples.begin() + static_cast<ptrdiff_t>(filled));
        filled += count;
        m_waitingStart += count;
    }
    return filled;
}

slipway::Result<bool> WindowsSource::ReadMore()
{
    m_waiting.clear();
    m_waitingStart = 0;
    DWORD flags = 0;
    LONGLONG time = 0;
    wil::com_ptr<IMFSample> sample;
    if (const HRESULT result = m_reader->ReadSample(AudioStream, 0, nullptr, &flags, &time, sample.put());
        FAILED(result))
    {
        return Describe(result, m_path);
    }
    if (sample)
    {
        wil::com_ptr<IMFMediaBuffer> buffer;
        THROW_IF_FAILED(sample->ConvertToContiguousBuffer(buffer.put()));
        BYTE* bytes = nullptr;
        DWORD length = 0;
        THROW_IF_FAILED(buffer->Lock(&bytes, nullptr, &length));
        const auto unlock = wil::scope_exit([&] { LOG_IF_FAILED(buffer->Unlock()); });
        const auto* const values = reinterpret_cast<const float*>(bytes);
        m_waiting.assign(values, values + length / sizeof(float) / 2 * 2);
        if (m_wantedFrame >= 0)
        {
            // Windows rounds the time of a frame down, so it means the nearest one.
            const int64_t start = slipway::MultiplyDivide(
                std::max<LONGLONG>(time, 0) + TicksPerSecond / m_frameRate / 2, m_frameRate, TicksPerSecond);
            const auto superfluous = static_cast<size_t>(std::max<int64_t>(m_wantedFrame - start, 0)) * 2;
            m_waitingStart = std::min(superfluous, m_waiting.size());
            if (superfluous < m_waiting.size())
            {
                m_wantedFrame = -1;
            }
        }
    }
    return (flags & MF_SOURCE_READERF_ENDOFSTREAM) == 0;
}

std::optional<slipway::FileError> WindowsSource::JumpTo(int64_t frame)
{
    m_waiting.clear();
    m_waitingStart = 0;
    m_wantedFrame = std::clamp<int64_t>(frame, 0, m_length);
    wil::unique_prop_variant place;
    THROW_IF_FAILED(InitPropVariantFromInt64(
        slipway::MultiplyDivide(m_wantedFrame, TicksPerSecond, m_frameRate), &place));
    const HRESULT result = m_reader->SetCurrentPosition(GUID_NULL, place);
    return FAILED(result) ? std::optional{Describe(result, m_path)} : std::nullopt;
}

int64_t WindowsSource::Length() const noexcept
{
    return m_length;
}

} // namespace mirrie
