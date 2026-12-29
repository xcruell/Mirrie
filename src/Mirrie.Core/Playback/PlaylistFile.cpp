#include "Playback/PlaylistFile.h"

#include <algorithm>
#include <cwctype>

#include <Windows.h>
#include <wil/filesystem.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/safecast.h>

#include "Slipway.Core/Operations/SafeFileWriter.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace mirrie
{

namespace
{

// Far more songs than anybody has. Whatever is larger is no playlist.
constexpr int64_t MostBytes = 64 * 1024 * 1024;

std::wstring ToText(std::string_view bytes)
{
    constexpr std::string_view Mark = "\xEF\xBB\xBF";
    if (bytes.starts_with(Mark))
    {
        bytes.remove_prefix(Mark.size());
    }
    if (const auto text = slipway::FromUtf8(bytes))
    {
        return *text;
    }
    // Old players write .m3u files with the characters of the country.
    const int size = wil::safe_cast<int>(bytes.size());
    const int length = MultiByteToWideChar(CP_ACP, 0, bytes.data(), size, nullptr, 0);
    THROW_LAST_ERROR_IF(length == 0);
    std::wstring text(static_cast<size_t>(length), L'\0');
    THROW_LAST_ERROR_IF(MultiByteToWideChar(CP_ACP, 0, bytes.data(), size, text.data(), length) == 0);
    return text;
}

std::wstring_view Trim(std::wstring_view line)
{
    const auto isEmpty = [](wchar_t letter) { return std::iswspace(letter) != 0; };
    while (!line.empty() && isEmpty(line.front()))
    {
        line.remove_prefix(1);
    }
    while (!line.empty() && isEmpty(line.back()))
    {
        line.remove_suffix(1);
    }
    return line;
}

std::wstring EndingOf(const std::filesystem::path& file)
{
    std::wstring ending = file.extension().wstring();
    std::ranges::transform(ending, ending.begin(), [](wchar_t letter) { return std::towlower(letter); });
    return ending;
}

} // namespace

bool IsPlaylist(const std::filesystem::path& file)
{
    const std::wstring ending = EndingOf(file);
    return ending == L".m3u8" || ending == L".m3u";
}

Playlist ReadPlaylist(std::string_view bytes, const std::filesystem::path& file)
{
    Playlist playlist;
    const std::wstring text = ToText(bytes);
    for (size_t start = 0; start < text.size();)
    {
        const size_t end = std::min(text.find(L'\n', start), text.size());
        const std::wstring_view line = Trim(std::wstring_view{text}.substr(start, end - start));
        start = end + 1;
        // Lines with # are comments, or say more about the song below.
        if (line.empty() || line.front() == L'#')
        {
            continue;
        }
        if (line.find(L"://") != std::wstring_view::npos)
        {
            ++playlist.leftOut;
            continue;
        }
        playlist.songs.push_back((file.parent_path() / std::filesystem::path{line}).lexically_normal());
    }
    return playlist;
}

slipway::Result<Playlist> LoadPlaylist(const std::filesystem::path& file)
{
    const wil::unique_hfile handle{CreateFileW(file.c_str(), GENERIC_READ,
                                               FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                               FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!handle)
    {
        return slipway::FileError::FromWin32(GetLastError(), file);
    }
    LARGE_INTEGER size{};
    THROW_IF_WIN32_BOOL_FALSE(GetFileSizeEx(handle.get(), &size));
    if (size.QuadPart > MostBytes)
    {
        return slipway::FileError::FromWin32(ERROR_FILE_TOO_LARGE, file);
    }
    std::string bytes(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    if (!ReadFile(handle.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr))
    {
        return slipway::FileError::FromWin32(GetLastError(), file);
    }
    bytes.resize(read);
    return ReadPlaylist(bytes, file);
}

std::string WritePlaylist(const std::vector<std::filesystem::path>& songs, const std::filesystem::path& file)
{
    std::string text = "#EXTM3U\r\n";
    for (const std::filesystem::path& song : songs)
    {
        const std::filesystem::path relative = song.lexically_relative(file.parent_path());
        const bool isBelow = !relative.empty() && *relative.begin() != L"..";
        std::wstring line = (isBelow ? relative : song).wstring();
        if (line.starts_with(L'#'))
        {
            // Would be a comment.
            line = L".\\" + line;
        }
        text += slipway::ToUtf8(line) + "\r\n";
    }
    return text;
}

std::optional<slipway::FileError> SavePlaylist(const std::vector<std::filesystem::path>& songs,
                                               const std::filesystem::path& file)
{
    std::optional<slipway::FileStamp> existing;
    if (const auto stamp = slipway::StampOf(file.wstring()); stamp.HasValue())
    {
        existing = stamp.Value();
    }
    else if (stamp.Error().kind != slipway::FileErrorKind::NotFound)
    {
        return stamp.Error();
    }
    const auto written = slipway::WriteFileSafely(file.wstring(), WritePlaylist(songs, file), existing);
    return written.HasValue() ? std::nullopt : std::optional{written.Error()};
}

} // namespace mirrie
