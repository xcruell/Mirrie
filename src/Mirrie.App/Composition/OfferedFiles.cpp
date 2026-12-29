#include "pch.h"
#include "Composition/Services.h"

#include "Language/Texts.h"
#include "Playback/SongFiles.h"

namespace mirrie
{

std::vector<slipway::FileType> OfferedFiles()
{
    const auto icons = slipway::ProgramDirectory() / L"icons" / L"file-types";
    std::vector<slipway::FileType> types{
        {L"music", CurrentTexts().musicFile(), icons / L"music.ico", {}},
        {L"playlist", CurrentTexts().playlist(), icons / L"playlist.ico", {L"m3u8", L"m3u"}}};
    for (const wchar_t* ending : SongEndings())
    {
        // Without the dot.
        types.front().extensions.emplace_back(ending + 1);
    }
    return types;
}

} // namespace mirrie
