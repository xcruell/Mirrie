#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "MusicFile.h"
#include "SampleSource.h"
#include "StereoMix.h"

namespace mirrie
{

// What MP3, FLAC, WAV and OGG files have in common. A library without any idea of Windows decodes each.
class LibrarySource : public SampleSource
{
public:
    [[nodiscard]] int FrameRate() const noexcept override;
    [[nodiscard]] int64_t Length() const noexcept override;
    [[nodiscard]] slipway::Result<size_t> Read(std::span<float> samples) override;
    [[nodiscard]] std::optional<slipway::FileError> JumpTo(int64_t frame) override;

protected:
    explicit LibrarySource(MusicFile file) noexcept;

    // False if the file has something that only Windows may know.
    [[nodiscard]] bool Describe(int64_t frameRate, int64_t channels, uint64_t length,
                                const SpeakerLists& speakers);

    // Returns how many frames were read. samples has space for all channels.
    [[nodiscard]] virtual size_t ReadFrames(float* samples, size_t frames) = 0;
    [[nodiscard]] virtual bool Seek(int64_t frame) = 0;

    MusicFile m_file;

private:
    int m_frameRate{};
    size_t m_channels{};
    int64_t m_length{};
    bool m_isAtEnd{};
    std::optional<StereoMix> m_mix;
    std::vector<float> m_unmixed;
};

// Each is null if the library cannot read the file after all.
[[nodiscard]] std::unique_ptr<SampleSource> OpenMp3(MusicFile file);
[[nodiscard]] std::unique_ptr<SampleSource> OpenFlac(MusicFile file);
[[nodiscard]] std::unique_ptr<SampleSource> OpenWave(MusicFile file);
[[nodiscard]] std::unique_ptr<SampleSource> OpenVorbis(MusicFile file);

// Null for all formats that are better left to Windows.
[[nodiscard]] slipway::Result<std::unique_ptr<SampleSource>> OpenWithLibrary(
    const std::filesystem::path& file);

struct SongTexts
{
    std::wstring title;
    std::wstring artist;
};

// What an OGG file says about itself, which Windows cannot read. Nothing for all other files.
[[nodiscard]] std::optional<SongTexts> ReadVorbisTexts(const std::filesystem::path& file);

} // namespace mirrie
