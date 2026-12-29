#include <CppUnitTest.h>

#include <cstring>

#include <wil/com.h>

#include "ImageSet.h"
#include "WaveFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace mirrie::tests
{

namespace
{

// The simplest format there is. Red on the left half, blue on the right one.
std::string RedAndBlue(int width, int height)
{
    const int line = (width * 3 + 3) / 4 * 4;
    std::string bytes(54 + static_cast<size_t>(line) * height, '\0');
    const auto put = [&bytes](size_t place, int32_t value) { std::memcpy(bytes.data() + place, &value, 4); };
    bytes[0] = 'B';
    bytes[1] = 'M';
    put(2, static_cast<int32_t>(bytes.size()));
    put(10, 54);
    put(14, 40);
    put(18, width);
    put(22, height);
    bytes[26] = 1;
    bytes[28] = 24;
    for (int row = 0; row < height; ++row)
    {
        for (int column = 0; column < width; ++column)
        {
            const size_t place = 54 + static_cast<size_t>(row) * line + static_cast<size_t>(column) * 3;
            bytes[place + (column < width / 2 ? 2 : 0)] = static_cast<char>(255);
        }
    }
    return bytes;
}

} // namespace

TEST_CLASS(ImageSetTests)
{
public:
    TEST_METHOD(ImagesFillTheirSizeWithoutBeingBent)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder{L"images"};
        (void)folder.Save(L"wide.bmp", RedAndBlue(400, 100));
        (void)folder.Save(L"tall.BMP", RedAndBlue(100, 400));
        (void)folder.Save(L"notes.txt", "no image");
        (void)folder.Save(L"broken.png", "no image either");
        const slipway::Result<ImageSet> images = LoadImages(folder.Path(), 1);
        Assert::IsTrue(images.HasValue());
        const ImageSet& set = images.Value();
        const size_t bytes = size_t{set.size.width} * set.size.height * 4;
        Assert::AreEqual(bytes * 2, set.pixels.size());
        for (size_t image = 0; image < 2; ++image)
        {
            const uint8_t* const row = set.pixels.data() + image * bytes + bytes / 2;
            const uint8_t* const left = row + size_t{set.size.width} / 4 * 4;
            const uint8_t* const right = row + size_t{set.size.width} * 3 / 4 * 4;
            Assert::IsTrue(left[2] > 200 && left[0] < 50);
            Assert::IsTrue(right[0] > 200 && right[2] < 50);
        }
    }

    TEST_METHOD(FoldersWithoutImagesAreNoError)
    {
        const TestFolder folder{L"no-images"};
        Assert::IsTrue(LoadImages(folder.Path(), 1).Value().pixels.empty());
        const auto missing = LoadImages(folder.Path() / L"missing", 1);
        Assert::IsFalse(missing.HasValue());
        Assert::IsTrue(missing.Error().kind == slipway::FileErrorKind::NotFound);
    }
};

} // namespace mirrie::tests
