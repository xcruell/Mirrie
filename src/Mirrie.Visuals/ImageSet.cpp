#include "ImageSet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <string>

#include "Slipway.Core/Platform/ImageFile.h"
#include "Slipway.Core/Platform/LocalContent.h"
#include "Styles/SeededRandom.h"

namespace mirrie
{

namespace
{

constexpr PictureSize ImageSize{1280, 720};
// They all lie in the memory of the graphics card.
constexpr size_t MostImages = 16;
// Of a panorama, only as much as that is worth the effort.
constexpr double LongestSide = 6000;

bool IsImage(const std::filesystem::path& file)
{
    constexpr std::array Endings{L".jpg", L".jpeg", L".png", L".webp", L".bmp", L".gif", L".tif", L".tiff"};
    std::wstring ending = file.extension().wstring();
    std::ranges::transform(ending, ending.begin(),
                           [](wchar_t letter) { return static_cast<wchar_t>(std::towlower(letter)); });
    return std::ranges::find(Endings, ending) != Endings.end();
}

slipway::Result<std::vector<std::filesystem::path>> FindImages(const std::filesystem::path& folder)
{
    std::vector<std::filesystem::path> files;
    std::error_code error;
    std::filesystem::directory_iterator entry{folder, error};
    for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error))
    {
        if (IsImage(entry->path()) && slipway::HasLocalContent(GetFileAttributesW(entry->path().c_str())))
        {
            files.push_back(entry->path());
        }
    }
    if (error)
    {
        return slipway::FileError::FromWin32(static_cast<unsigned long>(error.value()), folder.wstring());
    }
    // Drives do not agree on an order.
    std::ranges::sort(files);
    return files;
}

bool Covers(slipway::PixelSize size)
{
    return size.width >= static_cast<int>(ImageSize.width) &&
           size.height >= static_cast<int>(ImageSize.height);
}

// So large that it leaves no gap. Empty if it cannot be read.
std::optional<slipway::Picture> ReadLarge(const std::filesystem::path& file)
{
    const auto image = slipway::ImageFile::Open(file.wstring());
    if (!image)
    {
        return std::nullopt;
    }
    // A photo may lie on its side, which shows only when it is read.
    const slipway::PixelSize size = image->Size();
    for (const auto& [width, height] :
         {std::pair{size.width, size.height}, std::pair{size.height, size.width}})
    {
        const double factor = std::max(static_cast<double>(ImageSize.width) / width,
                                       static_cast<double>(ImageSize.height) / height);
        const double longer = std::ceil(std::max(width, height) * factor) + 2;
        if (longer > LongestSide)
        {
            continue;
        }
        std::optional<slipway::Picture> picture = image->Scale(static_cast<int>(longer));
        if (picture && Covers(picture->size))
        {
            return picture;
        }
    }
    return std::nullopt;
}

// The middle of it.
void Append(std::vector<uint8_t>& pixels, const slipway::Picture& picture)
{
    constexpr size_t Line = size_t{ImageSize.width} * slipway::BytesPerPixel;
    const auto left = (static_cast<size_t>(picture.size.width) - ImageSize.width) / 2;
    const auto top = (static_cast<size_t>(picture.size.height) - ImageSize.height) / 2;
    const size_t start = pixels.size();
    pixels.resize(start + Line * ImageSize.height);
    for (size_t row = 0; row < ImageSize.height; ++row)
    {
        const size_t source =
            ((top + row) * static_cast<size_t>(picture.size.width) + left) * slipway::BytesPerPixel;
        std::memcpy(pixels.data() + start + row * Line, picture.pixels.data() + source, Line);
    }
}

} // namespace

slipway::Result<ImageSet> LoadImages(const std::filesystem::path& folder, uint64_t seed)
{
    slipway::Result<std::vector<std::filesystem::path>> found = FindImages(folder);
    if (!found.HasValue())
    {
        return found.Error();
    }
    std::vector<std::filesystem::path> files = std::move(found).Value();
    SeededRandom random{seed};
    ImageSet images{.size = ImageSize};
    for (size_t count = 0; count < MostImages && !files.empty();)
    {
        const auto chosen = files.begin() + random.Whole(0, static_cast<int>(files.size()) - 1);
        if (const std::optional<slipway::Picture> picture = ReadLarge(*chosen))
        {
            Append(images.pixels, *picture);
            ++count;
        }
        files.erase(chosen);
    }
    return images;
}

} // namespace mirrie
