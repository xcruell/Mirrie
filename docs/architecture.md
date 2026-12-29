# Architecture

App → Video → Visuals and Audio → Core. Core knows neither sound devices nor graphics cards nor XAML. Visuals and Audio do not
know each other: `MusicFeatures` is the only thing that passes from the music to the picture. Only Video needs both. Windows, themes, dialogs,
settings, languages and updates come from Slipway, see its `docs/parts.md`.

## Threads

| Thread | Does | Must not |
|---|---|---|
| UI | Windows, commands, settings | Draw pictures, decode |
| Audio (`AudioOutput` of Slipway) | Takes finished sound out of `SoundBuffer` | Allocate, wait, read files, log, throw |
| Decoding (`Player`) | Opens files, decodes a little ahead, measures for `LiveFeatures` | |
| Analysis (`Player`) | Reads the whole song once in the background | |
| Drawing (`PictureThread`) | Everything on the graphics card | Touch XAML |
| Encoding (`VideoWriter`) | Writes frames and sound into a video | Touch the drawing device |
| Drawing again (`VideoRecording`) | Makes the second, smooth video with a graphics device of its own | Touch XAML |
| Songs (`SongLibrary`) | Searches folders, reads playlists, titles and covers, saves playlists | Touch the player |

They exchange data that never changes, queues without locks, and atomics. Two short locks remain: one between the UI
thread and the drawing thread for the options of the picture, and one inside `Player` for what the user wants. The audio
thread takes neither.

## Mirrie.Core

| Part | Responsible for | Thread |
|---|---|---|
| `Analysis/FeatureExtractor` | Cutting sound into short frames and measuring them | Decoding, analysis |
| `Analysis/FeatureShaper` | Making measurements independent of the volume, and smooth | Decoding, analysis |
| `Analysis/BeatTracker` | Tempo, beats, and how sure they are | Decoding, analysis |
| `Analysis/LiveFeatures` | `MusicFeatures` when only the past is known | Decoding |
| `Analysis/SongAnalysis` | `MusicFeatures` of a whole song, with drops that are still to come | Any, never changes |
| `Analysis/SongFeatures` | What is known about the song at the moment: live first, then the analysis | Decoding and analysis write, any reads |
| `Analysis/MusicFollower` | Joining both without a visible break, calming down in a pause | Drawing |
| `Playback/SoundBuffer` | Decoded sound on its way to the audio thread | Decoding writes, audio reads |
| `Playback/SongClock` | Which part of the song is audible at a moment | Audio writes, any reads |
| `Playback/PictureClock` | When the next picture appears, without trembling | Drawing |
| `Playback/Afterglow` | Letting the picture go on after the music, and fade before it rests | Drawing |
| `Playback/Resampler` | Bringing sound to the rate of the device, exact to the frame | Decoding, analysis |
| `Playback/StepTimer` | How many fixed steps belong to that moment | Drawing |
| `Playback/VideoTimeline` | Which frame of a video a step belongs to, and when another part of the sound begins | Drawing |
| `Playback/PlayQueue` | Which song comes when: order, shuffling, repeating, songs that cannot be read | UI |
| `Playback/PlaylistFile` | Reading and writing `.m3u8` | Songs |
| `Playback/SongFiles` | What counts as a song, and turning folders and playlists into songs | Songs |
| `Styles/StyleCatalog` | The styles and their rules, see [styles.md](styles.md) | Drawing, the list any |
| `Styles/Director` | What the music may do to the picture, joining two styles, and passing from one to the next | Drawing |
| `Styles/Stroke`, `Drift` | Noticing a stroke in the music, and values that wander over minutes | Drawing |
| `Styles/SongColors` | Colors out of a cover or an accent color | Songs, UI |
| `Styles/SavedVariations` | The variations that the user remembers, and their file | UI |
| `Styles/Effects` | How much glow, rays and particles the user wants, on top of any style | Drawing |
| `Styles/Palette`, `SeededRandom`, `Variation` | Colors, the only source of chance, and what makes a picture unique | Drawing |
| `Language/` | All texts, one file per language | UI |

## Mirrie.Audio

| Part | Responsible for | Thread |
|---|---|---|
| `AudioDecoder` | A file as samples at the wanted rate, whoever decodes it. Reads only. | The one that created it |
| `LibrarySource`, `StereoMix` | What MP3, FLAC, WAV and OGG have in common, choosing between them by the content of the file, and turning many speakers into two | The one that created it |
| `Mp3Source`, `FlacSource`, `WaveSource`, `VorbisSource` | One library each: `dr_libs` and `stb_vorbis` below `external`. Nobody else includes them. | The one that created it |
| `WindowsSource` | Everything else: M4A, AAC, WMA. The only class that knows Media Foundation. | The one that created it |
| `MusicFile`, `LibraryAccess` | Reading a file for the libraries, and remembering errors that they would take for its end | The one that created it |
| `SongMeasurement` | Measuring a whole file at once | Analysis |
| `TrackInfo` | Title, artist and cover of a file, as Windows knows them | Songs |
| `Player` | Connects them, and goes from song to song without a gap | Public functions: any |

## Mirrie.Visuals

Everything here belongs to the thread that draws.

| Part | Responsible for |
|---|---|
| `GraphicsDevice`, `PictureTexture`, `FrameGraph` | The graphics card, its pictures, and running one stage after the other |
| `VisualRenderer` | The order of the stages. Knows no window, clock or sound device. |
| `PictureSource` | Where the new light of a style comes from: a shader, or one of the two below |
| `LiquidFilm`, `GrowthColony` | A film of oil that really flows, and patterns that grow by simple rules |
| `FlashGuard` | Always the last stage. Keeps flashes below the limits of WCAG 2.3.1, like a limiter for sound: what flashes too often on a large area at once stays darker. Never blurs and never keeps anything of the last picture. On by default. |
| `RendererState`, `StateCarrier` | Everything that a renderer remembers from picture to picture, to be carried to another one |
| `VideoFrames` | Finished pictures on their way from the graphics card into a video |
| `ImageSet` | Images of a folder for styles that take some apart. Reads only, and nothing that lies in a cloud. |
| `QualityControl`, `WorkTimer` | A coarser picture if the graphics card is too slow, and how long it needs |
| `OffscreenPicture` | A target without a window, for `render.ps1` and the tests |

`Mirrie.Render` is the tool behind `render.ps1`. It uses the same renderer as the app.

## Mirrie.Video

| Part | Responsible for | Thread |
|---|---|---|
| `LiveRecording` | A video of what is shown, and a list of everything that is needed to draw it again | Drawing |
| `Rerendering` | Drawing that list again, one frame for each step | Drawing again |
| `SoundTrack` | The sound of a video, read from the songs again instead of from the sound device | Encoding |
| `VideoWriter` | Frames that wait to be encoded. Live ones may be left out, others never. | Any, encodes in its own |
| `VideoFile` | An MP4 file with H.264 and AAC. The only class that knows the encoder of Windows. Never replaces a file. | Encoding |

## Mirrie.App

| Part | Responsible for | Thread |
|---|---|---|
| `Rendering/PictureThread` | The drawing thread and its swap chain. Builds everything again when the graphics card is lost. | Public functions: UI |
| `ViewModels/PlaybackViewModel` | The queue, the song, its position and the volume. Turns events of `Player` into messages, and skips what cannot be read. | UI |
| `ViewModels/SongLibrary` | Everything about files that takes a while | Public functions: UI |
| `ViewModels/PictureViewModel` | Style, variation, colors, cover, images and options of the picture, also the remembered variations | UI |
| `ViewModels/VideoRecording` | Starting and stopping a video, its file, and drawing it again afterwards | Public functions: UI |
| `Views/PictureView` | Where the picture is and whether it can be seen | UI |
| `Views/QueuePanel`, `PicturePanels` | What opens above the bar: the songs, the styles, the remembered variations | UI |
| `Views/MediaControls` | Media keys, and what Windows shows about the song | UI |
| `Views/ControlBar`, `FloatingControls` | The bar on the picture, and letting it fade together with the mouse pointer | UI |
| `Composition/OfferedFiles` | The files that Windows can open with Mirrie, if the user turns that on | UI |
| `Views/SettingsPage`, `MainWindow` | Settings, commands, and what the window shows | UI |

## How a picture is made

```
source → tears → feedback → glow, rays, brightness; particles move   60 steps a second
source → feedback → particles → finish → FlashGuard → screen         as often as the screen shows pictures
```

The steps have a fixed length, so a style moves equally fast on every screen. They run slightly ahead of what is shown.
A picture between two steps is drawn anew from the values for that very moment (`StyleRules::Between`). Moving the last
picture a little further would be cheaper, but it tears at every edge, and one sees that.

## Decisions

- **Sound output, limiter and the queues between threads are shared.** They moved from Calloo to Slipway, because both
  programs need exactly the same there.
- **The drawing surface is our own.** The one of Calloo belongs to the UI thread and to Direct2D. Mirrie draws with
  compute shaders in a thread of its own, so that neither the window nor a slow effect disturbs the other.
- **Libraries decode what they can.** They cut the silence that encoders add to MP3 files, jump exactly to a frame, and know
  OGG, which Windows does not. What they refuse, for example a rare format inside a WAV file, still goes to Windows.
- **The picture never stops while one can see it.** After the music, it goes on calmly for 20 seconds and fades within 8. Only
  in the dark does the drawing thread rest. Every change by the user brings the light back.
- **The clock is our own.** The one of Calloo counts MIDI ticks with loops and speeds. Mirrie only has to know which
  frame of a file is audible.
- **Playing starts before the analysis is ready.** The first pictures follow `LiveFeatures`. `MusicFollower` goes over
  to `SongAnalysis` softly.
- **Effects are stages for all styles.** Particles follow the movement that a style draws anyway, so they fit to
  every style without knowing it. They stay out of the feedback, which moves differently and would leave copies behind.
- **No visible grids.** Torn pieces and the cells of `FlashGuard` pass softly into each other.
- **Nothing lags behind.** The feedback drops old light that the source no longer shows nearby (`trail`), and `FlashGuard`
  only takes light away from the present picture.
- **Shaders are compiled while building.** Mistakes stop the build, and the program starts faster.
- **The next song is decoded behind the present one**, into the same buffer. A mark tells the audio thread where it begins,
  so it cannot leave a gap. If the user wants something else meanwhile, the end of the buffer is thrown away and filled again.
- **A song is known by its number.** The picture may lag behind the player by the delay of the sound, so it asks for the
  song that is audible, not for the present one.
- **The style survives the song.** If styles change by themselves, a new song goes on with the visible one in a variation of
  its own. Otherwise it begins with the style that the user has chosen.
- **A video can be drawn again exactly.** `LiveRecording` keeps the state of the renderer at the start and the values of every
  step, not only the settings. The same steps give the same pictures, to the pixel, so the second video shows the same
  shapes and colors without a hitch. A test proves that for every style. Its frames show the steps themselves, while the
  live one shows what was on the screen.
- **While a video is recorded, the quality of the picture stays as it is**, because another size would be another picture.
- **One opened file is a queue of one song.** Mirrie does not add the rest of the folder by itself.
