#include "LibrarySource.h"

#include <algorithm>
#include <limits>

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis/stb_vorbis.c>

namespace mirrie
{

namespace
{

using Decoder = std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)>;

Decoder OpenDecoder(const MusicFile& file)
{
    int error = 0;
    return Decoder{stb_vorbis_open_file(file.Stream(), 0, &error, nullptr), stb_vorbis_close};
}

class VorbisSource : public LibrarySource
{
public:
    explicit VorbisSource(MusicFile file) noexcept : LibrarySource{std::move(file)} {}

    [[nodiscard]] bool Open()
    {
        m_decoder = OpenDecoder(m_file);
        if (!m_decoder)
        {
            return false;
        }
        const stb_vorbis_info info = stb_vorbis_get_info(m_decoder.get());
        m_channels = info.channels;
        const int64_t length = stb_vorbis_stream_length_in_samples64(m_decoder.get());
        return Describe(info.sample_rate, info.channels, static_cast<uint64_t>(std::max<int64_t>(length, 0)),
                        VorbisSpeakers);
    }

private:
    size_t ReadFrames(float* samples, size_t frames) override
    {
        const size_t most = static_cast<size_t>(std::numeric_limits<int>::max() / m_channels);
        const int numbers = static_cast<int>(std::min(frames, most)) * m_channels;
        return static_cast<size_t>(
            stb_vorbis_get_samples_float_interleaved(m_decoder.get(), m_channels, samples, numbers));
    }

    bool Seek(int64_t frame) override
    {
        return stb_vorbis_seek64(m_decoder.get(), frame) != 0;
    }

    int m_channels{};
    Decoder m_decoder{nullptr, stb_vorbis_close};
};

std::wstring FromUtf8(std::string_view text)
{
    const int length = static_cast<int>(text.size());
    std::wstring wide(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0)),
                      L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), length, wide.data(), static_cast<int>(wide.size()));
    return wide;
}

} // namespace

std::unique_ptr<SampleSource> OpenVorbis(MusicFile file)
{
    auto source = std::make_unique<VorbisSource>(std::move(file));
    return source->Open() ? std::move(source) : nullptr;
}

std::optional<SongTexts> ReadVorbisTexts(const std::filesystem::path& path)
{
    const slipway::Result<MusicFile> file = MusicFile::Open(path);
    if (!file.HasValue())
    {
        return std::nullopt;
    }
    const Decoder decoder = OpenDecoder(file.Value());
    if (!decoder)
    {
        return std::nullopt;
    }
    SongTexts texts;
    const stb_vorbis_comment comments = stb_vorbis_get_comment(decoder.get());
    for (int index = 0; index < comments.comment_list_length; ++index)
    {
        const std::string_view comment{comments.comment_list[index]};
        const size_t middle = comment.find('=');
        if (middle == std::string_view::npos)
        {
            continue;
        }
        const std::string name{comment.substr(0, middle)};
        const std::wstring value = FromUtf8(comment.substr(middle + 1));
        if (_stricmp(name.c_str(), "TITLE") == 0)
        {
            texts.title = value;
        }
        else if (_stricmp(name.c_str(), "ARTIST") == 0)
        {
            // Each artist has an entry.
            texts.artist += (texts.artist.empty() ? L"" : L"; ") + value;
        }
    }
    return texts;
}

} // namespace mirrie

// At the end, because it defines names of one letter.
#undef STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_INTEGER_CONVERSION
#include <stb_vorbis/stb_vorbis.c>
