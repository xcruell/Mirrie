#include "LibrarySource.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace mirrie
{

namespace
{

using Opener = std::unique_ptr<SampleSource> (*)(MusicFile);

// Names of files are not always right. Null if no library knows the content.
Opener OpenerFor(MusicFile& file)
{
    std::array<char, 12> start{};
    size_t length = file.Read(start.data(), start.size());
    const auto begins = [&](std::string_view mark) {
        return std::string_view{start.data(), length}.starts_with(mark);
    };
    if (begins("ID3") && length > 9)
    {
        // Texts and covers come first. Their size has seven bits in each byte.
        int64_t size = 10;
        for (size_t index = 0; index < 4; ++index)
        {
            size += int64_t{start[6 + index] & 0x7F} << (7 * (3 - index));
        }
        // They mostly belong to an MP3 file, which sometimes has empty space after them.
        length = file.Seek(size, SEEK_SET) ? file.Read(start.data(), start.size()) : 0;
        return begins("fLaC") ? OpenFlac : OpenMp3;
    }
    if (begins("fLaC"))
    {
        return OpenFlac;
    }
    if (begins("OggS"))
    {
        return OpenVorbis;
    }
    if ((begins("RIFF") || begins("RF64")) && std::string_view{start.data() + 8, 4} == "WAVE")
    {
        return OpenWave;
    }
    // MP3 files begin with their first piece of sound. AAC looks similar, but has no layer.
    const auto first = static_cast<uint8_t>(start[0]);
    const auto second = static_cast<uint8_t>(start[1]);
    const bool isMp3 = length > 1 && first == 0xFF && (second & 0xE0) == 0xE0 && (second & 0x06) != 0;
    return isMp3 ? OpenMp3 : nullptr;
}

} // namespace

LibrarySource::LibrarySource(MusicFile file) noexcept : m_file{std::move(file)} {}

bool LibrarySource::Describe(int64_t frameRate, int64_t channels, uint64_t length,
                             const SpeakerLists& speakers)
{
    constexpr int64_t LowestRate = 4000;
    constexpr int64_t HighestRate = 768000;
    // Many years. More is nonsense, and would not fit into the calculations.
    constexpr uint64_t LongestFrames = uint64_t{1} << 48;
    if (frameRate < LowestRate || frameRate > HighestRate || channels < 1 ||
        channels > StereoMix::MostChannels || length == 0 || length > LongestFrames)
    {
        return false;
    }
    m_frameRate = static_cast<int>(frameRate);
    m_channels = static_cast<size_t>(channels);
    m_length = static_cast<int64_t>(length);
    if (m_channels != 2)
    {
        m_mix.emplace(speakers[m_channels - 1]);
    }
    return true;
}

int LibrarySource::FrameRate() const noexcept
{
    return m_frameRate;
}

int64_t LibrarySource::Length() const noexcept
{
    return m_length;
}

slipway::Result<size_t> LibrarySource::Read(std::span<float> samples)
{
    if (m_isAtEnd)
    {
        return size_t{0};
    }
    const size_t wanted = samples.size() / 2;
    size_t frames = 0;
    if (m_mix)
    {
        m_unmixed.resize(wanted * m_channels);
        frames = ReadFrames(m_unmixed.data(), wanted);
        m_mix->Apply(m_unmixed, samples.first(frames * 2));
    }
    else
    {
        frames = ReadFrames(samples.data(), wanted);
    }
    if (const auto& error = m_file.Error())
    {
        return *error;
    }
    return frames * 2;
}

std::optional<slipway::FileError> LibrarySource::JumpTo(int64_t frame)
{
    m_isAtEnd = frame >= m_length;
    if (m_isAtEnd || Seek(frame))
    {
        return std::nullopt;
    }
    if (const auto& error = m_file.Error())
    {
        return *error;
    }
    return slipway::FileError{slipway::FileErrorKind::Damaged, ERROR_FILE_CORRUPT, m_file.Path()};
}

slipway::Result<std::unique_ptr<SampleSource>> OpenWithLibrary(const std::filesystem::path& path)
{
    slipway::Result<MusicFile> opened = MusicFile::Open(path);
    if (!opened.HasValue())
    {
        return opened.Error();
    }
    MusicFile file = std::move(opened).Value();
    const Opener open = OpenerFor(file);
    if (const auto& error = file.Error())
    {
        return *error;
    }
    return open && file.Seek(0, SEEK_SET) ? open(std::move(file)) : nullptr;
}

} // namespace mirrie
