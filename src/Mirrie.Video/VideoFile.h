#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

#include <Windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wil/com.h>
#include <wil/resource.h>

#include "PictureTexture.h"

namespace mirrie
{

// An MP4 file with H.264 and AAC, which every site and player understands. Windows does the encoding, on the
// graphics card if that can do it. Belongs to one thread, which needs COM.
class VideoFile
{
public:
    static constexpr int FramesPerSecond = 60;

    // Never takes the place of a file that exists. The size has to be even.
    VideoFile(const std::filesystem::path& file, PictureSize size);

    // Numbers count from the start of the video. Those that are missing show the frame before. The pixels
    // are NV12 without gaps.
    void AddFrame(int64_t number, std::span<const std::byte> pixels);
    // Pairs of left and right, one directly after the other.
    void AddSound(std::span<const int16_t> samples);
    // Without it, no player can open the file.
    void Finish();

private:
    void Connect(IMFByteStream* file, bool mayUseHardware);
    void Add(DWORD stream, const void* content, size_t bytes, int64_t start, int64_t length);

    // Media Foundation counts its users. Ends last.
    using Foundation = wil::unique_call<decltype(&::MFShutdown), ::MFShutdown, false>;
    Foundation m_foundation;
    PictureSize m_size;
    wil::com_ptr<IMFSinkWriter> m_writer;
    DWORD m_video{};
    DWORD m_sound{};
    int64_t m_soundFrames{};
};

} // namespace mirrie
