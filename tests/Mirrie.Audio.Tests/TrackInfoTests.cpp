#include <CppUnitTest.h>

#include <wil/com.h>

#include "AudioDecoder.h"
#include "Slipway.Core/Platform/PngImage.h"
#include "TrackInfo.h"
#include "WaveFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

std::string BigNumber(size_t number, int bits)
{
    std::string bytes;
    for (int index = 3; index >= 0; --index)
    {
        bytes += static_cast<char>(number >> (index * bits) & ((1u << bits) - 1));
    }
    return bytes;
}

std::string Entry(const std::string& name, const std::string& content)
{
    return name + BigNumber(content.size(), 8) + std::string(2, '\0') + content;
}

std::string TextEntry(const std::string& name, const std::wstring& text)
{
    // 1: with a mark for the order of the bytes.
    return Entry(name,
                 "\x01\xFF\xFE" + std::string{reinterpret_cast<const char*>(text.data()), text.size() * 2});
}

// Two seconds of silence in an MP3 file, with a title, an artist and a cover of one color.
std::string SilentMp3(const std::vector<char>& cover)
{
    const std::string picture =
        std::string{"\0image/png\0\x03\0", 13} + std::string{cover.begin(), cover.end()};
    const std::string entries =
        TextEntry("TIT2", L"Grüße 日本") + TextEntry("TPE1", L"Somebody") + Entry("APIC", picture);
    std::string file = std::string{"ID3\x03\0\0", 6} + BigNumber(entries.size(), 7) + entries;
    // 128 kbit/s and 44100 Hz.
    const std::string frame = "\xFF\xFB\x90\x44" + std::string(413, '\0');
    for (int index = 0; index < 77; ++index)
    {
        file += frame;
    }
    return file;
}

} // namespace

TEST_CLASS(TrackInfoTests)
{
public:
    TEST_METHOD(ReadsTitleArtistAndCover)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        slipway::Picture cover{.size = {300, 300}};
        for (int index = 0; index < 300 * 300; ++index)
        {
            cover.pixels.insert(cover.pixels.end(), {20, 90, 230, 255});
        }
        const auto file = m_folder.Save(L"song.mp3", SilentMp3(slipway::EncodePng(cover)));
        const TrackInfo info = ReadTrackInfo(file);
        Assert::IsFalse(info.error.has_value());
        Assert::AreEqual(L"Grüße 日本", info.title.c_str());
        Assert::AreEqual(L"Somebody", info.artist.c_str());
        Assert::IsTrue(info.cover && info.cover->size.width >= 100 && info.cover->size.width <= 512);
        Assert::IsTrue(info.cover->pixels.size() == slipway::ByteCount(info.cover->size));
        Assert::IsFalse(info.coverFile.empty());
        Assert::IsTrue(info.colors && (*info.colors)[1][0] > (*info.colors)[1][2]);
        // The cover is no second sound.
        Assert::IsTrue(AudioDecoder::Open(file, 48000).HasValue());
    }

    TEST_METHOD(ReadsTextsOfOggFiles)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TrackInfo info = ReadTrackInfo(MadeSound(L"first.ogg"));
        Assert::AreEqual(L"Tones", info.title.c_str());
        Assert::AreEqual(L"Mirrie", info.artist.c_str());
    }

    TEST_METHOD(SongsWithoutInfoAreFine)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TrackInfo info =
            ReadTrackInfo(m_folder.Save(L"plain.wav", WaveFile(std::vector<float>(9600), 48000)));
        Assert::IsTrue(info.title.empty() && info.artist.empty() && !info.cover && !info.colors &&
                       !info.error);
        Assert::IsTrue(ReadTrackInfo(m_folder.Path() / L"missing.mp3").error.has_value());
    }

private:
    TestFolder m_folder{L"TrackInfo"};
};

} // namespace mirrie::tests
