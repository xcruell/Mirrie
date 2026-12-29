#include "MusicFile.h"

#include <cstdlib>
#include <fcntl.h>
#include <io.h>

#include <wil/result.h>

namespace mirrie
{

MusicFile::MusicFile(wil::unique_file stream, std::wstring path) noexcept
    : m_stream{std::move(stream)}, m_path{std::move(path)}
{
}

slipway::Result<MusicFile> MusicFile::Open(const std::filesystem::path& file)
{
    wil::unique_hfile handle{CreateFileW(file.c_str(), GENERIC_READ,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (!handle)
    {
        return slipway::FileError::FromWin32(GetLastError(), file.wstring());
    }
    const int number = _open_osfhandle(reinterpret_cast<intptr_t>(handle.get()), _O_RDONLY | _O_BINARY);
    THROW_HR_IF(E_FAIL, number == -1);
    // Closing the number closes the handle.
    (void)handle.release();
    wil::unique_file stream{_fdopen(number, "rb")};
    if (!stream)
    {
        _close(number);
        THROW_HR(E_FAIL);
    }
    return MusicFile{std::move(stream), file.wstring()};
}

size_t MusicFile::Read(void* target, size_t bytes) noexcept
{
    return fread(target, 1, bytes, m_stream.get());
}

bool MusicFile::Seek(int64_t offset, int from) noexcept
{
    return _fseeki64(m_stream.get(), offset, from) == 0;
}

int64_t MusicFile::Place() noexcept
{
    return _ftelli64(m_stream.get());
}

const std::optional<slipway::FileError>& MusicFile::Error() noexcept
{
    if (!m_error && ferror(m_stream.get()) != 0)
    {
        unsigned long code = 0;
        _get_doserrno(&code);
        m_error = slipway::FileError::FromWin32(code != 0 ? code : ERROR_READ_FAULT, m_path);
    }
    return m_error;
}

FILE* MusicFile::Stream() const noexcept
{
    return m_stream.get();
}

const std::wstring& MusicFile::Path() const noexcept
{
    return m_path;
}

} // namespace mirrie
