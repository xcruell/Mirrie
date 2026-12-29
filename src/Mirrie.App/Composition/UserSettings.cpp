#include "pch.h"
#include "Composition/UserSettings.h"

#include "Slipway/Controls/Motion.h"

namespace mirrie
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;

constexpr std::pair<Quality, const wchar_t*> QualityNames[]{
    {Quality::Automatic, L"automatic"}, {Quality::Saving, L"saving"}, {Quality::High, L"high"}};
constexpr std::pair<Mixing, const wchar_t*> MixingNames[]{
    {Mixing::ByChance, L"byChance"}, {Mixing::Never, L"never"}, {Mixing::Chosen, L"chosen"}};
constexpr std::pair<ChangePace, const wchar_t*> PaceNames[]{
    {ChangePace::Rare, L"rare"}, {ChangePace::Normal, L"normal"}, {ChangePace::Often, L"often"}};
constexpr std::pair<PictureColors, const wchar_t*> ColorsNames[]{{PictureColors::Automatic, L"automatic"},
                                                                 {PictureColors::Cover, L"cover"},
                                                                 {PictureColors::Program, L"program"}};
constexpr std::pair<Repeat, const wchar_t*> RepeatNames[]{
    {Repeat::Off, L"off"}, {Repeat::All, L"all"}, {Repeat::One, L"one"}};
// For whoever has turned off the animations of Windows.
constexpr float CalmTrip = 0.15f;

// Somebody may have changed the file by hand.
double ReadWithin(IJsonObject* object, const wchar_t* name, double least, double most, double usual)
{
    return std::clamp(slipway::ReadNumber(object, name).value_or(usual), least, most);
}

Effects ReadEffects(IJsonObject* object)
{
    const auto read = [object](const wchar_t* name, float usual) {
        return static_cast<float>(ReadWithin(object, name, 0, Effects::Most, usual));
    };
    const Effects usual;
    return {.glow = read(L"glow", usual.glow),
            .rays = read(L"rays", usual.rays),
            .particles = read(L"particles", usual.particles)};
}

PictureSettings ReadPicture(IJsonObject* object)
{
    PictureSettings picture;
    // A style from a newer version may be unknown here.
    picture.style = FindStyle(slipway::ReadText(object, L"style")).value_or(picture.style);
    slipway::ReadChoice(object, L"mixing", MixingNames, picture.mixing);
    picture.companion = FindStyle(slipway::ReadText(object, L"companion")).value_or(picture.companion);
    picture.direction.changesStyle = slipway::ReadFlag(object, L"changesStyle").value_or(true);
    slipway::ReadChoice(object, L"changePace", PaceNames, picture.direction.pace);
    picture.direction.isShuffled = slipway::ReadFlag(object, L"stylesShuffled").value_or(true);
    slipway::ReadChoice(object, L"colors", ColorsNames, picture.colors);
    picture.showsCover = slipway::ReadFlag(object, L"showCover").value_or(true);
    picture.imageFolder = slipway::ReadText(object, L"imageFolder");
    picture.trip = static_cast<float>(
        ReadWithin(object, L"trip", Variation::CalmestTrip, Variation::WildestTrip, picture.trip));
    picture.effects = ReadEffects(object);
    slipway::ReadChoice(object, L"quality", QualityNames, picture.quality);
    picture.isGuarded = slipway::ReadFlag(object, L"flashProtection").value_or(true);
    picture.soundDelay =
        ReadWithin(object, L"soundDelay", PictureSettings::LeastDelay, PictureSettings::MostDelay, 0);
    return picture;
}

slipway::JsonObject WritePicture(const PictureSettings& picture)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteText(object.get(), L"style", StyleWith(picture.style).name);
    slipway::WriteChoice(object.get(), L"mixing", MixingNames, picture.mixing);
    slipway::WriteText(object.get(), L"companion", StyleWith(picture.companion).name);
    slipway::WriteFlag(object.get(), L"changesStyle", picture.direction.changesStyle);
    slipway::WriteChoice(object.get(), L"changePace", PaceNames, picture.direction.pace);
    slipway::WriteFlag(object.get(), L"stylesShuffled", picture.direction.isShuffled);
    slipway::WriteChoice(object.get(), L"colors", ColorsNames, picture.colors);
    slipway::WriteFlag(object.get(), L"showCover", picture.showsCover);
    slipway::WriteText(object.get(), L"imageFolder", picture.imageFolder);
    slipway::WriteNumber(object.get(), L"trip", picture.trip);
    slipway::WriteNumber(object.get(), L"glow", picture.effects.glow);
    slipway::WriteNumber(object.get(), L"rays", picture.effects.rays);
    slipway::WriteNumber(object.get(), L"particles", picture.effects.particles);
    slipway::WriteChoice(object.get(), L"quality", QualityNames, picture.quality);
    slipway::WriteFlag(object.get(), L"flashProtection", picture.isGuarded);
    slipway::WriteNumber(object.get(), L"soundDelay", picture.soundDelay);
    return object;
}

slipway::JsonObject CreateEntries(const Settings& settings)
{
    const slipway::JsonObject object = slipway::CreateJsonObject();
    slipway::WriteSettings(object.get(), settings.shared);
    slipway::WriteChild(object.get(), L"picture", WritePicture(settings.picture));
    slipway::WriteNumber(object.get(), L"volume", settings.volume);
    slipway::WriteFlag(object.get(), L"shuffle", settings.isShuffled);
    slipway::WriteChoice(object.get(), L"repeat", RepeatNames, settings.repeat);
    slipway::WriteFlag(object.get(), L"rendersAgain", settings.rendersAgain);
    slipway::WriteFlag(object.get(), L"hasSeenFlashNotice", settings.hasSeenFlashNotice);
    return object;
}

} // namespace

slipway::Result<Settings> SettingsStore::Load() const
{
    const slipway::Result<slipway::JsonObject> object = m_file.Load();
    if (!object.HasValue())
    {
        return object.Error();
    }
    Settings settings;
    IJsonObject* const entries = object.Value().get();
    if (!entries)
    {
        settings.shared.isFirstStart = true;
        if (!slipway::AnimationsEnabled())
        {
            settings.picture.trip = CalmTrip;
        }
        return settings;
    }
    slipway::ReadSettings(entries, settings.shared);
    if (const slipway::JsonObject picture = slipway::ReadChild(entries, L"picture"))
    {
        settings.picture = ReadPicture(picture.get());
    }
    settings.volume = ReadWithin(entries, L"volume", 0, 1, settings.volume);
    settings.isShuffled = slipway::ReadFlag(entries, L"shuffle").value_or(false);
    slipway::ReadChoice(entries, L"repeat", RepeatNames, settings.repeat);
    settings.rendersAgain = slipway::ReadFlag(entries, L"rendersAgain").value_or(true);
    settings.hasSeenFlashNotice = slipway::ReadFlag(entries, L"hasSeenFlashNotice").value_or(false);
    return settings;
}

std::optional<slipway::FileError> SettingsStore::Save(const Settings& settings,
                                                      const Settings* previous) const
{
    return m_file.Save(CreateEntries(settings), previous ? CreateEntries(*previous) : nullptr,
                       slipway::OptionalSettingNames());
}

} // namespace mirrie
