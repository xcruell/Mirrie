#pragma once

#include "Slipway.Core/Language/Phrase.h"

namespace mirrie
{

using slipway::Phrase;

// Everything Mirrie shows to the user, apart from what Slipway brings along. Names of styles stay as they
// are. Every language has a file with one of these.
struct Texts
{
    // Commands
    Phrase<> menu;
    Phrase<> open;
    Phrase<> openFolder;
    Phrase<> recentFiles;
    Phrase<> play;
    Phrase<> pause;
    Phrase<> toStart;
    Phrase<> back;
    Phrase<> forward;
    Phrase<> nextSong;
    Phrase<> previousSong;
    Phrase<> shuffle;
    Phrase<> repeatOff;
    Phrase<> repeatAll;
    Phrase<> repeatOne;
    Phrase<> changeRepeat;
    Phrase<> queue;
    Phrase<> addSongs;
    Phrase<> savePlaylist;
    Phrase<> removeSong;
    Phrase<> louder;
    Phrase<> quieter;
    Phrase<> nextStyle;
    Phrase<> newVariation;
    Phrase<> rememberVariation;
    Phrase<> alwaysForSong;
    Phrase<> variations;
    Phrase<> forgetVariation;
    Phrase<> moreTrip;
    Phrase<> lessTrip;
    Phrase<> recordVideo;
    Phrase<> stopRecording;
    Phrase<> fullScreen;

    // Control bar and start page
    Phrase<> position;
    Phrase<> volume;
    Phrase<> emptyTitle;
    Phrase<> emptyHint;

    // Notices
    Phrase<> noDevice;
    Phrase<> deviceInUse;
    Phrase<> deviceChanged;
    Phrase<1> unreadableSongs;
    Phrase<1> leftOut;
    Phrase<> noSongs;
    Phrase<> renderingVideo;
    Phrase<1> videoSaved;
    Phrase<> openVideos;
    Phrase<> noImages;

    // Settings
    Phrase<> picture;
    Phrase<> style;
    Phrase<> mixedWith;
    Phrase<> unmixed;
    Phrase<> changesStyle;
    Phrase<> changesStyleHint;
    Phrase<> pace;
    Phrase<> rarely;
    Phrase<> normally;
    Phrase<> often;
    Phrase<> order;
    Phrase<> byChance;
    Phrase<> inTurn;
    Phrase<> tripHint;
    Phrase<> quality;
    Phrase<> automatic;
    Phrase<> saving;
    Phrase<> high;
    Phrase<> qualityHint;
    Phrase<> effects;
    Phrase<> glow;
    Phrase<> rays;
    Phrase<> particles;
    Phrase<> colors;
    Phrase<> fromStyle;
    Phrase<> fromCover;
    Phrase<> fromProgram;
    Phrase<> colorsHint;
    Phrase<> showCover;
    Phrase<> showCoverHint;
    Phrase<> images;
    Phrase<> ownFolder;
    Phrase<> imagesHint;
    Phrase<> effectsHint;
    Phrase<> video;
    Phrase<> renderAgain;
    Phrase<> renderAgainHint;
    Phrase<> flashGuard;
    Phrase<> flashGuardHint;
    Phrase<> turnOffTitle;
    Phrase<> turnOffWarning;
    Phrase<> turnOff;
    Phrase<> keepOn;

    // First start
    Phrase<> flashNoticeTitle;
    Phrase<> flashNotice;
    Phrase<> understood;

    // Settings of the sound, and what Mirrie contains
    Phrase<> playback;
    Phrase<> soundDelay;
    Phrase<> soundDelayHint;
    Phrase<> musicFile;
    Phrase<> playlist;
    Phrase<> credits;
};

extern const Texts English;
extern const Texts German;
extern const Texts Spanish;
extern const Texts French;
extern const Texts Italian;
extern const Texts Portuguese;
extern const Texts Russian;
extern const Texts Chinese;
extern const Texts Japanese;
extern const Texts Korean;
extern const Texts Polish;
extern const Texts Dutch;
extern const Texts Turkish;
extern const Texts Ukrainian;
extern const Texts Swedish;
extern const Texts Czech;
extern const Texts Norwegian;
extern const Texts Finnish;
extern const Texts Romanian;
extern const Texts Indonesian;
extern const Texts Vietnamese;
extern const Texts Hungarian;

// In the language that slipway::ChooseLanguage has set.
[[nodiscard]] const Texts& CurrentTexts() noexcept;

} // namespace mirrie
