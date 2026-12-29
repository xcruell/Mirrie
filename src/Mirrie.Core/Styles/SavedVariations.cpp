#include "Styles/SavedVariations.h"

#include <algorithm>
#include <format>

#include "Slipway.Core/Platform/Json.h"

namespace mirrie
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;

// Raised as soon as an older version could not read the file any more.
constexpr double FileVersion = 1;

std::optional<uint64_t> ReadSeed(IJsonObject* object)
{
    // As text, because the numbers of JSON are not exact enough.
    const std::wstring text = slipway::ReadText(object, L"seed");
    wchar_t* end = nullptr;
    const uint64_t seed = std::wcstoull(text.c_str(), &end, 16);
    return text.empty() || *end != L'\0' ? std::nullopt : std::optional{seed};
}

std::vector<SavedVariation> Read(IJsonObject* object, const wchar_t* name)
{
    std::vector<SavedVariation> variations;
    for (const slipway::JsonObject& entry : slipway::ReadObjects(object, name))
    {
        SavedVariation saved{.name = slipway::ReadText(entry.get(), L"name")};
        const std::optional<StyleId> style = FindStyle(slipway::ReadText(entry.get(), L"style"));
        const std::optional<uint64_t> seed = ReadSeed(entry.get());
        if (saved.name.empty() || !style || !seed)
        {
            continue;
        }
        const std::optional<StyleId> companion = FindStyle(slipway::ReadText(entry.get(), L"companion"));
        saved.variation.style = *style;
        saved.variation.seed = *seed;
        saved.variation.trip = std::clamp(
            static_cast<float>(slipway::ReadNumber(entry.get(), L"trip").value_or(saved.variation.trip)),
            Variation::CalmestTrip, Variation::WildestTrip);
        saved.variation.mixing = companion ? Mixing::Chosen : Mixing::Never;
        saved.variation.companion = companion.value_or(saved.variation.companion);
        SavedVariations::Put(variations, std::move(saved));
    }
    return variations;
}

void Write(IJsonObject* object, const wchar_t* name, const std::vector<SavedVariation>& variations)
{
    slipway::WriteObjects(object, name, variations, [](IJsonObject* entry, const SavedVariation& saved) {
        slipway::WriteText(entry, L"name", saved.name);
        slipway::WriteText(entry, L"style", StyleWith(saved.variation.style).name);
        if (const std::optional<StyleId> companion = CompanionOf(saved.variation))
        {
            slipway::WriteText(entry, L"companion", StyleWith(*companion).name);
        }
        slipway::WriteText(entry, L"seed", std::format(L"{:016X}", saved.variation.seed));
        slipway::WriteNumber(entry, L"trip", saved.variation.trip);
    });
}

} // namespace

void SavedVariations::Put(std::vector<SavedVariation>& variations, SavedVariation variation)
{
    const auto same = std::ranges::find(variations, variation.name, &SavedVariation::name);
    if (same == variations.end())
    {
        variations.push_back(std::move(variation));
    }
    else
    {
        *same = std::move(variation);
    }
}

void SavedVariations::Remove(std::vector<SavedVariation>& variations, const std::wstring& name)
{
    std::erase_if(variations, [&](const SavedVariation& saved) { return saved.name == name; });
}

const Variation* SavedVariations::Find(const std::vector<SavedVariation>& variations,
                                       const std::wstring& name)
{
    const auto found = std::ranges::find(variations, name, &SavedVariation::name);
    return found == variations.end() ? nullptr : &found->variation;
}

std::wstring NameOf(const Variation& variation)
{
    std::wstring name = StyleWith(variation.style).name;
    if (const std::optional<StyleId> companion = CompanionOf(variation))
    {
        name += std::format(L" + {}", StyleWith(*companion).name);
    }
    return std::format(L"{} {:04X}", name, variation.seed & 0xFFFF);
}

VariationsFile::VariationsFile(std::filesystem::path file, const slipway::ProgramIdentity& program)
    : m_file{std::move(file), program}
{
}

slipway::Result<SavedVariations> VariationsFile::Load() const
{
    const slipway::Result<slipway::JsonObject> object = m_file.Load();
    if (!object.HasValue())
    {
        return object.Error();
    }
    IJsonObject* const entries = object.Value().get();
    if (!entries)
    {
        return SavedVariations{};
    }
    return SavedVariations{Read(entries, L"remembered"), Read(entries, L"songs")};
}

std::optional<slipway::FileError> VariationsFile::Save(const SavedVariations& variations) const
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteNumber(object.get(), L"version", FileVersion);
    Write(object.get(), L"remembered", variations.remembered);
    Write(object.get(), L"songs", variations.ofSongs);
    return m_file.Save(object, nullptr, {});
}

} // namespace mirrie
