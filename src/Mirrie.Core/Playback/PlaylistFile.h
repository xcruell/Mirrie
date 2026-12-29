#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Slipway.Core/Domain/Result.h"

namespace mirrie
{

struct Playlist
{
    std::vector<std::filesystem::path> songs;
    // Addresses on the internet. Mirrie never goes there.
    int leftOut{};
};

// Lists of songs as .m3u8 and .m3u, which nearly every player understands.
[[nodiscard]] bool IsPlaylist(const std::filesystem::path& file);
// file only tells where relative paths begin.
[[nodiscard]] Playlist ReadPlaylist(std::string_view bytes, const std::filesystem::path& file);
[[nodiscard]] slipway::Result<Playlist> LoadPlaylist(const std::filesystem::path& file);

// Songs beside or below the file get relative paths, so that the whole folder can move.
[[nodiscard]] std::string WritePlaylist(const std::vector<std::filesystem::path>& songs,
                                        const std::filesystem::path& file);
// Replaces an existing file, because the user has confirmed that in the dialog of Windows. Safely, so there
// is always a complete one.
[[nodiscard]] std::optional<slipway::FileError> SavePlaylist(const std::vector<std::filesystem::path>& songs,
                                                             const std::filesystem::path& file);

} // namespace mirrie
