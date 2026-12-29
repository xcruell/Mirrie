#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>

#include <wil/resource.h>

#include "Slipway.Core/Domain/Result.h"

namespace mirrie
{

// A file that is only read. Remembers errors, because the libraries take them for the end of the file.
class MusicFile
{
public:
    // Others may go on using, renaming or deleting the file.
    [[nodiscard]] static slipway::Result<MusicFile> Open(const std::filesystem::path& file);

    // Less than bytes only at the end or after an error.
    [[nodiscard]] size_t Read(void* target, size_t bytes) noexcept;
    // From where is one of SEEK_SET, SEEK_CUR and SEEK_END.
    [[nodiscard]] bool Seek(int64_t offset, int from) noexcept;
    [[nodiscard]] int64_t Place() noexcept;
    // The first one since the file was opened.
    [[nodiscard]] const std::optional<slipway::FileError>& Error() noexcept;

    // For libraries that read by themselves. Stays the property of this object.
    [[nodiscard]] FILE* Stream() const noexcept;
    [[nodiscard]] const std::wstring& Path() const noexcept;

private:
    MusicFile(wil::unique_file stream, std::wstring path) noexcept;

    wil::unique_file m_stream;
    std::wstring m_path;
    std::optional<slipway::FileError> m_error;
};

} // namespace mirrie
