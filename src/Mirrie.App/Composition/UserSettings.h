#pragma once

#include "Playback/PlayQueue.h"
#include "ProgramVersion.h"
#include "QualityControl.h"
#include "Slipway.Core/Settings/SettingsFile.h"
#include "Slipway/Composition/UserSettings.h"
#include "Styles/Director.h"
#include "Styles/Effects.h"
#include "Styles/Variation.h"

namespace mirrie
{

// The only place with the name of the program.
inline constexpr slipway::ProgramIdentity Identity{L"Mirrie", L"xcruell/Mirrie"};

inline constexpr const wchar_t* Version = L"" MIRRIE_VERSION_TEXT;

enum class PictureColors
{
    // The style chooses.
    Automatic,
    // Of the song. The style chooses if there is none.
    Cover,
    // The color style of the program.
    Program,
};

struct PictureSettings
{
    static constexpr float StandardTrip = 0.5f;
    // In milliseconds.
    static constexpr double LeastDelay = -100;
    static constexpr double MostDelay = 500;

    StyleId style{StyleId::Aurora};
    Mixing mixing{Mixing::ByChance};
    // Only if it is chosen.
    StyleId companion{StyleId::LiquidCrystal};
    Direction direction;
    PictureColors colors{PictureColors::Automatic};
    bool showsCover{true};
    // For styles that take images apart. Empty for the cover.
    std::wstring imageFolder;
    float trip{StandardTrip};
    Effects effects;
    Quality quality{Quality::Automatic};
    // Large areas may not flash too often.
    bool isGuarded{true};
    // How much later than its picture the sound arrives, for example with Bluetooth headphones.
    double soundDelay{};
};

struct Settings
{
    slipway::Settings shared;
    PictureSettings picture;
    // From 0 to 1.
    double volume{1};
    bool isShuffled{};
    Repeat repeat{Repeat::Off};
    // A video is drawn once more after it was recorded, without any hitch.
    bool rendersAgain{true};
    bool hasSeenFlashNotice{};
};

class SettingsStore
{
public:
    [[nodiscard]] slipway::Result<Settings> Load() const;
    [[nodiscard]] std::optional<slipway::FileError> Save(const Settings& settings,
                                                         const Settings* previous) const;

private:
    slipway::SettingsFile m_file{slipway::SettingsFilePath(Identity), Identity};
};

using UserSettings = slipway::StoredSettings<SettingsStore, Settings>;

} // namespace mirrie
