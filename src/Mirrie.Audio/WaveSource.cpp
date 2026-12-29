#include "LibraryAccess.h"
#include "LibrarySource.h"

#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include <dr_libs/dr_wav.h>

namespace mirrie
{

namespace
{

class WaveSource : public LibrarySource
{
public:
    explicit WaveSource(MusicFile file) noexcept : LibrarySource{std::move(file)} {}
    ~WaveSource() override
    {
        if (m_isOpen)
        {
            drwav_uninit(&m_decoder);
        }
    }
    WaveSource(const WaveSource&) = delete;
    WaveSource& operator=(const WaveSource&) = delete;

    [[nodiscard]] bool Open()
    {
        m_isOpen = drwav_init(&m_decoder, ReadFrom, SeekIn<drwav_bool32, drwav_seek_origin>,
                              PlaceIn<drwav_bool32, drwav_int64>, &m_file, nullptr) != 0;
        return m_isOpen && KnowsFormat() &&
               Describe(m_decoder.sampleRate, m_decoder.channels, m_decoder.totalPCMFrameCount,
                        UsualSpeakers);
    }

private:
    // A WAV file may contain anything, even MP3.
    [[nodiscard]] bool KnowsFormat() const noexcept
    {
        switch (m_decoder.translatedFormatTag)
        {
        case DR_WAVE_FORMAT_PCM:
        case DR_WAVE_FORMAT_ADPCM:
        case DR_WAVE_FORMAT_IEEE_FLOAT:
        case DR_WAVE_FORMAT_ALAW:
        case DR_WAVE_FORMAT_MULAW:
        case DR_WAVE_FORMAT_DVI_ADPCM:
            return true;
        default:
            return false;
        }
    }

    size_t ReadFrames(float* samples, size_t frames) override
    {
        return static_cast<size_t>(drwav_read_pcm_frames_f32(&m_decoder, frames, samples));
    }

    bool Seek(int64_t frame) override
    {
        return drwav_seek_to_pcm_frame(&m_decoder, static_cast<drwav_uint64>(frame)) != 0;
    }

    drwav m_decoder{};
    bool m_isOpen{};
};

} // namespace

std::unique_ptr<SampleSource> OpenWave(MusicFile file)
{
    auto source = std::make_unique<WaveSource>(std::move(file));
    return source->Open() ? std::move(source) : nullptr;
}

} // namespace mirrie
