#include "Playback/SongFiles.h"

#include <algorithm>
#include <array>

#include <Windows.h>
#include <shlwapi.h>

#include "Playback/PlaylistFile.h"

namespace mirrie
{

namespace
{

constexpr std::array Endings{L".mp3", L".m4a", L".aac", L".wav", L".flac", L".ogg", L".wma"};

bool ComesFirst(const std::filesystem::path& left, const std::filesystem::path& right)
{
    // 2 before 10.
    return StrCmpLogicalW(left.c_str(), right.c_str()) < 0;
}

void AddFolder(const std::filesystem::path& folder, FoundSongs& found, const std::stop_token& stop)
{
    std::vector<std::filesystem::path> songs;
    std::vector<std::filesystem::path> folders;
    std::error_code error;
    for (std::filesystem::directory_iterator entry{folder, error}, end;
         !error && entry != end && !stop.stop_requested(); entry.increment(error))
    {
        std::error_code unknown;
        // Links to other folders could lead around in circles.
        const auto kind = entry->symlink_status(unknown).type();
        if (kind == std::filesystem::file_type::directory)
        {
            folders.push_back(entry->path());
        }
        else if (IsSong(entry->path()))
        {
            songs.push_back(entry->path());
        }
    }
    if (error)
    {
        found.errors.push_back(
            slipway::FileError::FromWin32(static_cast<unsigned long>(error.value()), folder));
    }
    std::ranges::sort(songs, ComesFirst);
    std::ranges::sort(folders, ComesFirst);
    found.songs.insert(found.songs.end(), songs.begin(), songs.end());
    for (const std::filesystem::path& inner : folders)
    {
        if (stop.stop_requested())
        {
            return;
        }
        AddFolder(inner, found, stop);
    }
}

} // namespace

std::span<const wchar_t* const> SongEndings() noexcept
{
    return Endings;
}

bool IsSong(const std::filesystem::path& file)
{
    const std::wstring ending = file.extension().wstring();
    return std::ranges::any_of(Endings,
                               [&](const wchar_t* known) { return _wcsicmp(ending.c_str(), known) == 0; });
}

FoundSongs FindSongs(const std::vector<std::filesystem::path>& paths, const std::stop_token& stop)
{
    FoundSongs found;
    for (const std::filesystem::path& path : paths)
    {
        std::error_code error;
        if (std::filesystem::is_directory(path, error))
        {
            AddFolder(path, found, stop);
        }
        else if (IsPlaylist(path))
        {
            const auto playlist = LoadPlaylist(path);
            if (!playlist.HasValue())
            {
                found.errors.push_back(playlist.Error());
                continue;
            }
            found.songs.insert(found.songs.end(), playlist.Value().songs.begin(),
                               playlist.Value().songs.end());
            found.leftOut += playlist.Value().leftOut;
        }
        else
        {
            // Whoever opens another file by hand should learn why it does not play.
            found.songs.push_back(path);
        }
    }
    return found;
}

} // namespace mirrie
