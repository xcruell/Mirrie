<div align="center">

<img src="assets/icons/app/mirrie.svg" width="112" alt="Mirrie logo">

# Mirrie

**A music player whose picture listens.**

[![Release](https://img.shields.io/github/v/release/xcruell/Mirrie?style=for-the-badge&color=3A9BF5)](https://github.com/xcruell/Mirrie/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/xcruell/Mirrie/total?style=for-the-badge&color=2CC9B5)](https://github.com/xcruell/Mirrie/releases)
![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=for-the-badge)
![C++20](https://img.shields.io/badge/C%2B%2B-20-9A6BF5?style=for-the-badge)
[![License](https://img.shields.io/github/license/xcruell/Mirrie?style=for-the-badge&color=F2793A)](LICENSE)

[**Download**](https://github.com/xcruell/Mirrie/releases/latest) · [What it can do](#what-it-can-do) · [Screenshots](#screenshots) · [Build](#build-it-yourself) · [Translations](#translations)

<img src="docs/screenshots/aurora.png" width="900" alt="Curtains of blue and golden light behind the controls and the queue of the player">

</div>

Open a song, a folder or a playlist, and the music plays at once, with a picture that is drawn from it. Mirrie listens ahead: it knows where the beat is and when the drop comes, so the picture builds up to it instead of only twitching with the volume.

The "Mirrie Dancers" are what people in Shetland call the northern lights.

> [!WARNING]
> **The pictures move fast and can flash strongly.** If you or someone watching is sensitive to flashing light, please be careful. A flash protection is on from the start. It keeps large areas from flashing too often, but it is no medical guarantee. You can turn it off in the settings.

> [!NOTE]
> Mirrie is new. If something breaks or a song looks dull, please [tell me](https://github.com/xcruell/Mirrie/issues).

## Install

Get the newest version from the [releases](https://github.com/xcruell/Mirrie/releases/latest). There are two downloads with the same program inside:

- **`Mirrie-<version>-x64.zip`** is the one I recommend. Unpack all of it and start `Mirrie.exe`.
- **`Mirrie-<version>-x64.exe`** is a single file. At the first start it unpacks itself to `%LOCALAPPDATA%\Programs\Mirrie`, which a few virus scanners wrongly find suspicious. A newer one replaces the version there.

No administrator rights are needed. Mirrie runs on 64-bit Windows 10 22H2 and Windows 11, and wants a graphics card with DirectX 11. If yours is slow, the picture gets coarser by itself.

Mirrie is not signed, so Windows may show a blue warning at the first start. **More info**, then **Run anyway** gets you past it.

To get rid of Mirrie, delete its folder. Your settings are in `%APPDATA%\Mirrie`, everything else it has stored in `%LOCALAPPDATA%\Mirrie`.

## What it can do

### The picture

- Thirteen styles: Aurora, Wormhole, Melt, Liquid Crystal, Growth, Fractal Dive, Signal, Event Horizon, War in Space, Spectrogram, Ferrofluid, Abyss and Datamosh
- Datamosh takes covers apart, or images from a folder of yours
- Two styles can work on the same picture, and one melts into the next where the song allows it
- **Trip**, one slider from calm to completely over the top
- The same song always starts with the same variation. Roll the dice for another one, remember those you like, or keep one for a song
- Colors from the style, from the cover of the song, or from the color style of the program
- The cover appears in the picture now and then, and dissolves
- **Record a video** of what you see and set, as MP4 with the sound. Afterwards, Mirrie can draw it once more at smooth 60 pictures a second, with exactly the same shapes and colors
- Full screen, with controls that disappear while you watch

### The music

- MP3, M4A, AAC, FLAC, OGG, WAV and WMA
- Songs follow each other without a gap, and the silence that MP3 files hide at both ends is cut
- A queue that you can arrange, with shuffle and repeat, and playlists as `.m3u8`
- The media keys of your keyboard and headphones work
- A setting for headphones whose sound comes later than the picture

Your music files are only ever read, never changed.

## Screenshots

| War in Space | Fractal Dive |
|:---:|:---:|
| <img src="docs/screenshots/war-in-space.png" alt="Spaceships that fire at each other in front of a green nebula"> | <img src="docs/screenshots/fractal-dive.png" alt="Dark jagged shapes with burning edges, winding into the center"> |
| **Ferrofluid** | **Event Horizon** |
| <img src="docs/screenshots/ferrofluid.png" alt="Shining spikes of a black liquid under purple light"> | <img src="docs/screenshots/event-horizon.png" alt="A black hole in a glowing disc"> |

## Privacy

Mirrie works offline. The only request it ever makes is the one to GitHub when you click **Check for updates**, and it downloads a new version only after you confirm it. There is no telemetry and no account. It looks up nothing about your songs.

## Build it yourself

You need Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools** and **Windows 11 SDK (10.0.26100)**.

```powershell
git clone --recurse-submodules https://github.com/xcruell/Mirrie
cd Mirrie
powershell -ExecutionPolicy Bypass -File run.ps1
```

Clone it with Git, because the source code downloads of GitHub leave out the submodule. If there is a folder `Slipway` beside the one of Mirrie, the build uses that one instead. `test.ps1` runs the tests, `render.ps1` draws a song into an overview without a window, [docs/architecture.md](docs/architecture.md) explains how the code is organized, and [docs/styles.md](docs/styles.md) how to add a style.

## More from me

- [Skerry](https://github.com/xcruell/Skerry): a file manager with tabs, split view and a start page of your own
- [Tystie](https://github.com/xcruell/Tystie): a text editor that takes good care of your text
- [Calloo](https://github.com/xcruell/Calloo): a MIDI player with falling notes, for listening, practicing and editing

All of them are built on [Slipway](https://github.com/xcruell/Slipway), which brings the window, the themes and the settings.

## Credits

The icons are based on the Fluent UI System Icons by Microsoft, the flags are from circle-flags. MP3, FLAC and WAV files are decoded by dr_libs, OGG files by stb_vorbis. [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) lists everything with its license.

Mirrie itself is under the [MIT license](LICENSE).

## Translations

Mirrie comes in 22 languages: English, Chinese (simplified), Czech, Dutch, Finnish, French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese (Brazil), Romanian, Russian, Spanish, Swedish, Turkish, Ukrainian and Vietnamese.

**All of them were translated by AI, and no native speaker has read them yet.** Some sentences will sound odd, and some may be plain wrong.

If you spot something in your language, I would be glad about your help. [Open an issue](https://github.com/xcruell/Mirrie/issues) with the better wording, or send a pull request if you prefer. Even a single word helps, and I will credit you here for it.

The texts are in [`src/Mirrie.Core/Language`](src/Mirrie.Core/Language), one file per language. The ones that all my programs share, such as the settings page, are in [Slipway](https://github.com/xcruell/Slipway/tree/main/src/Slipway.Core/Language).
