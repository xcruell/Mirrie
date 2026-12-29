#include "LibraryAccess.h"
#include "LibrarySource.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#include <dr_libs/dr_flac.h>

namespace mirrie
{

namespace
{

class FlacSource : public LibrarySource
{
public:
    explicit FlacSource(MusicFile file) noexcept : LibrarySource{std::move(file)} {}

    [[nodiscard]] bool Open()
    {
        m_decoder.reset(drflac_open(ReadFrom, SeekIn<drflac_bool32, drflac_seek_origin>,
                                    PlaceIn<drflac_bool32, drflac_int64>, &m_file, nullptr));
        return m_decoder && Describe(m_decoder->sampleRate, m_decoder->channels,
                                     m_decoder->totalPCMFrameCount, UsualSpeakers);
    }

private:
    size_t ReadFrames(float* samples, size_t frames) override
    {
        return static_cast<size_t>(drflac_read_pcm_frames_f32(m_decoder.get(), frames, samples));
    }

    bool Seek(int64_t frame) override
    {
        return drflac_seek_to_pcm_frame(m_decoder.get(), static_cast<drflac_uint64>(frame)) != 0;
    }

    std::unique_ptr<drflac, decltype(&drflac_close)> m_decoder{nullptr, drflac_close};
};

} // namespace

std::unique_ptr<SampleSource> OpenFlac(MusicFile file)
{
    auto source = std::make_unique<FlacSource>(std::move(file));
    return source->Open() ? std::move(source) : nullptr;
}

} // namespace mirrie
