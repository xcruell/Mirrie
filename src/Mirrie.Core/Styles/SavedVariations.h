#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ProgramFolders.h"
#include "Slipway.Core/Settings/SettingsFile.h"
#include "Styles/Variation.h"

namespace mirrie
{

struct SavedVariation
{
    std::wstring name;
    Variation variation;
};

// The variations that the user wants to see again, and the ones that belong to a song.
struct SavedVariations
{
    std::vector<SavedVariation> remembered;
    // The name is the one of the song.
    std::vector<SavedVariation> ofSongs;

    // Takes the place of one with the same name.
    static void Put(std::vector<SavedVariation>& variations, SavedVariation variation);
    static void Remove(std::vector<SavedVariation>& variations, const std::wstring& name);
    [[nodiscard]] static const Variation* Find(const std::vector<SavedVariation>& variations,
                                               const std::wstring& name);
};

// Names the styles and tells variations of the same ones apart.
[[nodiscard]] std::wstring NameOf(const Variation& variation);

// A small JSON file.
class VariationsFile
{
public:
    VariationsFile(std::filesystem::path file, const slipway::ProgramIdentity& program);

    // Empty without a file. Variations with a style that this version does not know are left out, but stay in
    // the file as long as nothing is saved.
    [[nodiscard]] slipway::Result<SavedVariations> Load() const;
    [[nodiscard]] std::optional<slipway::FileError> Save(const SavedVariations& variations) const;

private:
    slipway::SettingsFile m_file;
};

} // namespace mirrie
