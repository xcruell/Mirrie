#include "LibraryAccess.h"
#include "LibrarySource.h"

#include <algorithm>

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DR_MP3_FLOAT_OUTPUT
#include <dr_libs/dr_mp3.h>

namespace mirrie
{

namespace
{

class Mp3Source : public LibrarySource
{
public:
    explicit Mp3Source(MusicFile file) noexcept : LibrarySource{std::move(file)} {}
    ~Mp3Source() override
    {
        if (m_isOpen)
        {
            drmp3_uninit(&m_decoder);
        }
    }
    Mp3Source(const Mp3Source&) = delete;
    Mp3Source& operator=(const Mp3Source&) = delete;

    [[nodiscard]] bool Open()
    {
        m_isOpen = drmp3_init(&m_decoder, ReadFrom, SeekIn<drmp3_bool32, drmp3_seek_origin>,
                              PlaceIn<drmp3_bool32, drmp3_int64>, nullptr, &m_file, nullptr) != 0;
        // Knows how much silence was added while encoding, and leaves it out. Files that do not say how long
        // they are, are read once for that.
        return m_isOpen && Describe(m_decoder.sampleRate, m_decoder.channels,
                                    drmp3_get_pcm_frame_count(&m_decoder), UsualSpeakers);
    }

private:
    size_t ReadFrames(float* samples, size_t frames) override
    {
        return static_cast<size_t>(drmp3_read_pcm_frames_f32(&m_decoder, frames, samples));
    }

    bool Seek(int64_t frame) override
    {
        if (frame > 0 && m_places.empty() && !FindPlaces())
        {
            return false;
        }
        return drmp3_seek_to_pcm_frame(&m_decoder, static_cast<drmp3_uint64>(frame)) != 0;
    }

    // Without them, each jump would decode everything from the start.
    [[nodiscard]] bool FindPlaces()
    {
        constexpr int64_t SecondsBetween = 2;
        constexpr int64_t MostPlaces = 10000;
        auto count = static_cast<drmp3_uint32>(
            std::clamp<int64_t>(Length() / FrameRate() / SecondsBetween, 1, MostPlaces));
        m_places.resize(count);
        if (!drmp3_calculate_seek_points(&m_decoder, &count, m_places.data()))
        {
            m_places.clear();
            return false;
        }
        m_places.resize(count);
        return drmp3_bind_seek_table(&m_decoder, count, m_places.data()) != 0;
    }

    drmp3 m_decoder{};
    bool m_isOpen{};
    std::vector<drmp3_seek_point> m_places;
};

} // namespace

std::unique_ptr<SampleSource> OpenMp3(MusicFile file)
{
    auto source = std::make_unique<Mp3Source>(std::move(file));
    return source->Open() ? std::move(source) : nullptr;
}

} // namespace mirrie
