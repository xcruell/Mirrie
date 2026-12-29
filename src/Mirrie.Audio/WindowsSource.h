#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wil/com.h>
#include <wil/resource.h>

#include "SampleSource.h"

namespace mirrie
{

// A file that Windows decodes, already at the wanted rate. Belongs to one thread, which needs COM.
class WindowsSource : public SampleSource
{
public:
    [[nodiscard]] static slipway::Result<std::unique_ptr<SampleSource>> Open(
        const std::filesystem::path& file, int frameRate);

    [[nodiscard]] int FrameRate() const noexcept override;
    [[nodiscard]] int64_t Length() const noexcept override;
    [[nodiscard]] slipway::Result<size_t> Read(std::span<float> samples) override;
    [[nodiscard]] std::optional<slipway::FileError> JumpTo(int64_t frame) override;

private:
    WindowsSource(std::wstring path, int frameRate);

    [[nodiscard]] HRESULT Connect();

    // False at the end.
    [[nodiscard]] slipway::Result<bool> ReadMore();

    // Media Foundation counts its users.
    using Foundation = wil::unique_call<decltype(&::MFShutdown), ::MFShutdown, false>;
    Foundation m_foundation;
    std::wstring m_path;
    int m_frameRate;
    wil::com_ptr<IMFSourceReader> m_reader;
    int64_t m_length{};
    // What Windows has delivered but nobody has read yet.
    std::vector<float> m_waiting;
    size_t m_waitingStart{};
    // After a jump, Windows starts a little too early.
    int64_t m_wantedFrame{-1};
};

} // namespace mirrie
