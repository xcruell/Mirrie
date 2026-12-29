#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace mirrie::tests
{

// A fresh, empty folder below %TEMP%\MirrieTest that is removed again at the end.
class TestFolder
{
public:
    explicit TestFolder(const wchar_t* name);
    ~TestFolder();
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;

    [[nodiscard]] std::filesystem::path Save(const wchar_t* name, const std::string& bytes) const;
    [[nodiscard]] const std::filesystem::path& Path() const noexcept;

private:
    std::filesystem::path m_path;
};

// One of the files next to the tests, see scripts/MakeTestSounds.ps1.
[[nodiscard]] std::filesystem::path MadeSound(const wchar_t* name);

// With 16 bits, as in most files.
[[nodiscard]] std::string WaveFile(const std::vector<float>& samples, int rate);

} // namespace mirrie::tests
