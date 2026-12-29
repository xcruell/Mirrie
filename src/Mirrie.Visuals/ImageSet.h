#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "PictureTexture.h"
#include "Slipway.Core/Domain/Result.h"

namespace mirrie
{

// Images of the same size, one after the other, that styles take apart. BGRA.
struct ImageSet
{
    PictureSize size;
    std::vector<uint8_t> pixels;
};

// Some of the images in a folder, without the ones in the folders below. Another seed chooses others. What
// only lies in a cloud is left alone. Only reads. Blocks, and needs COM on the calling thread. Without any
// image, there are no pixels.
[[nodiscard]] slipway::Result<ImageSet> LoadImages(const std::filesystem::path& folder, uint64_t seed);

} // namespace mirrie
