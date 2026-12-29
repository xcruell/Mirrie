#pragma once

#include <filesystem>
#include <span>
#include <stop_token>
#include <vector>

#include "Slipway.Core/Domain/FileError.h"

namespace mirrie
{

// What Windows can decode by itself, in small letters.
[[nodiscard]] std::span<const wchar_t* const> SongEndings() noexcept;
[[nodiscard]] bool IsSong(const std::filesystem::path& file);

struct FoundSongs
{
    std::vector<std::filesystem::path> songs;
    // Folders and playlists that could not be read.
    std::vector<slipway::FileError> errors;
    // Addresses on the internet in playlists.
    int leftOut{};
};

// Turns whatever the user has opened into songs: files as they are, playlists into their songs, and folders
// into the songs in them and in the folders below, sorted as Windows sorts names. Only reads. May take a
// while, so it belongs on a thread in the background.
[[nodiscard]] FoundSongs FindSongs(const std::vector<std::filesystem::path>& paths,
                                   const std::stop_token& stop);

} // namespace mirrie
