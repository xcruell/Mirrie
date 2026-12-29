#include "TrackInfo.h"

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <propkey.h>
#include <propsys.h>
#include <propvarutil.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "LibrarySource.h"
#include "Slipway.Core/Platform/PngImage.h"

#pragma comment(lib, "propsys.lib")

namespace mirrie
{

namespace
{

constexpr int CoverSize = 512;

std::wstring ReadText(IPropertyStore* properties, const PROPERTYKEY& key)
{
    wil::unique_prop_variant value;
    THROW_IF_FAILED(properties->GetValue(key, &value));
    if (value.vt == VT_EMPTY)
    {
        return {};
    }
    // Several artists are joined.
    wil::unique_cotaskmem_string text;
    THROW_IF_FAILED(PropVariantToStringAlloc(value, &text));
    return text.get();
}

std::optional<slipway::Picture> CopyPixels(HBITMAP bitmap)
{
    BITMAP description{};
    THROW_LAST_ERROR_IF(GetObjectW(bitmap, sizeof(description), &description) == 0);
    slipway::Picture picture{.size = {description.bmWidth, description.bmHeight}};
    picture.pixels.resize(slipway::ByteCount(picture.size));
    BITMAPINFO format{.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                    .biWidth = picture.size.width,
                                    // Top row first.
                                    .biHeight = -picture.size.height,
                                    .biPlanes = 1,
                                    .biBitCount = 32,
                                    .biCompression = BI_RGB}};
    const wil::unique_hdc_window screen{wil::GetDC(nullptr)};
    const int lines = GetDIBits(screen.get(), bitmap, 0, static_cast<UINT>(picture.size.height),
                                picture.pixels.data(), &format, DIB_RGB_COLORS);
    return lines == picture.size.height ? std::optional{std::move(picture)} : std::nullopt;
}

std::optional<slipway::Picture> ReadCover(const std::filesystem::path& file)
{
    wil::com_ptr<IShellItemImageFactory> images;
    if (FAILED(SHCreateItemFromParsingName(file.c_str(), nullptr, IID_PPV_ARGS(&images))))
    {
        return std::nullopt;
    }
    wil::unique_hbitmap bitmap;
    // Fails if there is only an icon.
    if (FAILED(images->GetImage({CoverSize, CoverSize}, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &bitmap)))
    {
        return std::nullopt;
    }
    return CopyPixels(bitmap.get());
}

} // namespace

TrackInfo ReadTrackInfo(const std::filesystem::path& file)
{
    TrackInfo info;
    wil::com_ptr<IPropertyStore> properties;
    if (const HRESULT result = SHGetPropertyStoreFromParsingName(file.c_str(), nullptr, GPS_BESTEFFORT,
                                                                 IID_PPV_ARGS(&properties));
        FAILED(result))
    {
        info.error = slipway::FileError::FromHresult(result, file.wstring());
        return info;
    }
    info.title = ReadText(properties.get(), PKEY_Title);
    info.artist = ReadText(properties.get(), PKEY_Music_Artist);
    if (info.title.empty() && info.artist.empty())
    {
        // Windows knows nothing about OGG files unless an extension is installed.
        if (std::optional<SongTexts> own = ReadVorbisTexts(file))
        {
            info.title = std::move(own->title);
            info.artist = std::move(own->artist);
        }
    }
    info.cover = ReadCover(file);
    if (info.cover)
    {
        info.coverFile = slipway::EncodePng(*info.cover);
        info.colors = ColorsOf(info.cover->pixels);
    }
    return info;
}

} // namespace mirrie
