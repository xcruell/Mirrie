#include "WaveFile.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>

#include <Windows.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

namespace mirrie::tests
{

namespace
{

template <typename Number> void Append(std::string& bytes, Number number)
{
    bytes.append(reinterpret_cast<const char*>(&number), sizeof(number));
}

} // namespace

TestFolder::TestFolder(const wchar_t* name)
    : m_path{std::filesystem::temp_directory_path() / L"MirrieTest" /
             (std::wstring{name} + std::to_wstring(GetCurrentProcessId()))}
{
    std::filesystem::remove_all(m_path);
    std::filesystem::create_directories(m_path);
}

TestFolder::~TestFolder()
{
    std::filesystem::remove_all(m_path);
}

std::filesystem::path TestFolder::Save(const wchar_t* name, const std::string& bytes) const
{
    const std::filesystem::path file = m_path / name;
    std::ofstream{file, std::ios::binary} << bytes;
    return file;
}

const std::filesystem::path& TestFolder::Path() const noexcept
{
    return m_path;
}

std::filesystem::path MadeSound(const wchar_t* name)
{
    const std::filesystem::path tests{wil::GetModuleFileNameW<std::wstring>(wil::GetModuleInstanceHandle())};
    return tests.parent_path() / L"Sounds" / name;
}

std::string WaveFile(const std::vector<float>& samples, int rate)
{
    std::string data;
    for (const float sample : samples)
    {
        Append(data, static_cast<int16_t>(std::lround(std::clamp(sample, -1.0f, 1.0f) * 32767)));
    }
    std::string bytes = "RIFF";
    Append(bytes, static_cast<uint32_t>(36 + data.size()));
    bytes += "WAVEfmt ";
    Append(bytes, uint32_t{16});
    Append(bytes, uint16_t{1});
    Append(bytes, uint16_t{2});
    Append(bytes, static_cast<uint32_t>(rate));
    Append(bytes, static_cast<uint32_t>(rate * 4));
    Append(bytes, uint16_t{4});
    Append(bytes, uint16_t{16});
    bytes += "data";
    Append(bytes, static_cast<uint32_t>(data.size()));
    return bytes + data;
}

} // namespace mirrie::tests
