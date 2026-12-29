#include "VideoFile.h"

#include <cstring>

#include <codecapi.h>
#include <mferror.h>
#include <wil/result.h>

#include "SoundTrack.h"

namespace mirrie
{

namespace
{

constexpr int64_t TicksPerSecond = 10'000'000;
// Fine light in front of a dark background needs more than a film does.
constexpr double BitsPerPixel = 0.17;
constexpr UINT32 SoundBytesPerSecond = 24'000;
constexpr UINT32 BytesPerSoundFrame = 2 * sizeof(int16_t);

wil::com_ptr<IMFMediaType> CreateType(const GUID& major, const GUID& minor)
{
    wil::com_ptr<IMFMediaType> type;
    THROW_IF_FAILED(MFCreateMediaType(type.put()));
    THROW_IF_FAILED(type->SetGUID(MF_MT_MAJOR_TYPE, major));
    THROW_IF_FAILED(type->SetGUID(MF_MT_SUBTYPE, minor));
    return type;
}

wil::com_ptr<IMFMediaType> CreateVideoType(const GUID& format, PictureSize size)
{
    const auto type = CreateType(MFMediaType_Video, format);
    THROW_IF_FAILED(MFSetAttributeSize(type.get(), MF_MT_FRAME_SIZE, size.width, size.height));
    THROW_IF_FAILED(MFSetAttributeRatio(type.get(), MF_MT_FRAME_RATE, VideoFile::FramesPerSecond, 1));
    THROW_IF_FAILED(MFSetAttributeRatio(type.get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    // As VideoPixels.hlsl writes the colors.
    THROW_IF_FAILED(type->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235));
    return type;
}

wil::com_ptr<IMFMediaType> CreateSoundType(const GUID& format, UINT32 bytesPerSecond)
{
    const auto type = CreateType(MFMediaType_Audio, format);
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, SoundTrack::FrameRate));
    THROW_IF_FAILED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond));
    return type;
}

} // namespace

VideoFile::VideoFile(const std::filesystem::path& file, PictureSize size) : m_size{size}
{
    THROW_HR_IF(E_INVALIDARG,
                size.width == 0 || size.height == 0 || size.width % 2 != 0 || size.height % 2 != 0);
    THROW_IF_FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    m_foundation.activate();
    wil::com_ptr<IMFByteStream> stream;
    THROW_IF_FAILED(MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_FAIL_IF_EXIST, MF_FILEFLAGS_NONE,
                                 file.c_str(), stream.put()));
    try
    {
        Connect(stream.get(), true);
    }
    catch (const wil::ResultException&)
    {
        // Some graphics cards refuse certain sizes. The processor takes them all.
        THROW_IF_FAILED(stream->SetLength(0));
        THROW_IF_FAILED(stream->SetCurrentPosition(0));
        Connect(stream.get(), false);
    }
}

void VideoFile::Connect(IMFByteStream* file, bool mayUseHardware)
{
    m_writer.reset();
    wil::com_ptr<IMFAttributes> options;
    THROW_IF_FAILED(MFCreateAttributes(options.put(), 2));
    THROW_IF_FAILED(options->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4));
    THROW_IF_FAILED(
        options->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, mayUseHardware ? TRUE : FALSE));
    THROW_IF_FAILED(MFCreateSinkWriterFromURL(nullptr, file, options.get(), m_writer.put()));

    const auto video = CreateVideoType(MFVideoFormat_H264, m_size);
    const double bits = BitsPerPixel * m_size.width * m_size.height * FramesPerSecond;
    THROW_IF_FAILED(video->SetUINT32(MF_MT_AVG_BITRATE, static_cast<UINT32>(bits)));
    THROW_IF_FAILED(video->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High));
    THROW_IF_FAILED(m_writer->AddStream(video.get(), &m_video));
    const auto pixels = CreateVideoType(MFVideoFormat_NV12, m_size);
    THROW_IF_FAILED(pixels->SetUINT32(MF_MT_DEFAULT_STRIDE, m_size.width));
    THROW_IF_FAILED(m_writer->SetInputMediaType(m_video, pixels.get(), nullptr));

    const auto sound = CreateSoundType(MFAudioFormat_AAC, SoundBytesPerSecond);
    THROW_IF_FAILED(m_writer->AddStream(sound.get(), &m_sound));
    const auto samples = CreateSoundType(MFAudioFormat_PCM, SoundTrack::FrameRate * BytesPerSoundFrame);
    THROW_IF_FAILED(samples->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, BytesPerSoundFrame));
    THROW_IF_FAILED(m_writer->SetInputMediaType(m_sound, samples.get(), nullptr));
    THROW_IF_FAILED(m_writer->BeginWriting());
}

void VideoFile::Add(DWORD stream, const void* content, size_t bytes, int64_t start, int64_t length)
{
    wil::com_ptr<IMFMediaBuffer> buffer;
    THROW_IF_FAILED(MFCreateMemoryBuffer(static_cast<DWORD>(bytes), buffer.put()));
    BYTE* target = nullptr;
    THROW_IF_FAILED(buffer->Lock(&target, nullptr, nullptr));
    std::memcpy(target, content, bytes);
    THROW_IF_FAILED(buffer->Unlock());
    THROW_IF_FAILED(buffer->SetCurrentLength(static_cast<DWORD>(bytes)));
    wil::com_ptr<IMFSample> sample;
    THROW_IF_FAILED(MFCreateSample(sample.put()));
    THROW_IF_FAILED(sample->AddBuffer(buffer.get()));
    THROW_IF_FAILED(sample->SetSampleTime(start));
    THROW_IF_FAILED(sample->SetSampleDuration(length));
    THROW_IF_FAILED(m_writer->WriteSample(stream, sample.get()));
}

void VideoFile::AddFrame(int64_t number, std::span<const std::byte> pixels)
{
    THROW_HR_IF(E_INVALIDARG, pixels.size() != size_t{m_size.width} * m_size.height * 3 / 2);
    const int64_t start = number * TicksPerSecond / FramesPerSecond;
    const int64_t end = (number + 1) * TicksPerSecond / FramesPerSecond;
    Add(m_video, pixels.data(), pixels.size_bytes(), start, end - start);
}

void VideoFile::AddSound(std::span<const int16_t> samples)
{
    const int64_t start = m_soundFrames * TicksPerSecond / SoundTrack::FrameRate;
    m_soundFrames += static_cast<int64_t>(samples.size() / 2);
    const int64_t end = m_soundFrames * TicksPerSecond / SoundTrack::FrameRate;
    Add(m_sound, samples.data(), samples.size_bytes(), start, end - start);
}

void VideoFile::Finish()
{
    THROW_IF_FAILED(m_writer->Finalize());
}

} // namespace mirrie
