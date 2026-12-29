#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/FileError.h"
#include "Slipway.Core/Domain/Picture.h"
#include "Styles/SongColors.h"

namespace mirrie
{

// What a file says about its song. Whatever it does not say is empty.
struct TrackInfo
{
    std::wstring title;
    std::wstring artist;
    // No larger than 512 pixels on each side.
    std::optional<slipway::Picture> cover;
    // The same as the content of a PNG file, for other programs.
    std::vector<char> coverFile;
    std::optional<SongColors> colors;
    // Why the texts are missing. Without a cover, nobody has to know why.
    std::optional<slipway::FileError> error;
};

// Asks Windows, which knows most formats. Only reads. May take a while, and needs a thread with COM.
[[nodiscard]] TrackInfo ReadTrackInfo(const std::filesystem::path& file);

} // namespace mirrie
