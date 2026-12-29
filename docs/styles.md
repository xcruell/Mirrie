# Styles

A style is a set of rules. In each step it gets `MusicFeatures` and the "Trip", and answers with `StageValues`: numbers
for the stages that all styles share. It draws nothing itself. `Between` gives the same values for a moment on the way
to the last step: only what moves goes back a little.

The `Director` stands above them. It decides how much a calm verse, a build-up and a drop may do, adds the values of a second
style (`AddTo`), and lets one style melt into the next. It also changes the colors to the ones of the cover or of the program,
and lets the cover appear now and then. The cover becomes part of the feedback, so every style takes it apart in its own way.

| Style | Idea | Source shader |
|---|---|---|
| Aurora | Curtains of light in the wind. The style of the first start. | `AuroraSource.hlsl` |
| Wormhole | An endless flight through a tunnel. A new section begins exactly at the drop. | `WormholeSource.hlsl` |
| Melt | A film of oil that flows, and that the bass stirs. | `Liquid*.hlsl` |
| Liquid Crystal | Colors that slide along each other like wet paint behind glass. | `CrystalSource.hlsl` |
| Growth | Patterns that grow and divide like something alive. | `Growth*.hlsl` |
| Fractal Dive | A dive into a Julia set that never reaches the ground. | `FractalSource.hlsl` |
| Signal | The sound as a line, on an old monitor that films itself. | `SignalSource.hlsl` |
| Event Horizon | A black hole that bends the light of its own disc. | `HorizonSource.hlsl` |
| War in Space | Two fleets that fire at each other on the strokes. | `WarSource.hlsl` |
| Spectrogram | The sound of the last seconds as a landscape: pitch across, time along. | `SpectrogramSource.hlsl` |
| Ferrofluid | A black liquid that raises spikes in the field of the bass. | `FerrofluidSource.hlsl` |
| Abyss | Glowing creatures in the deep sea. | `AbyssSource.hlsl` |
| Datamosh | A video that has lost its key frames: the movement of one image drags the colors of another. | `DatamoshSource.hlsl` |

Datamosh needs images. They come from the cover of the song, or from a folder that the user has chosen (`LoadImages`).
Without any, it makes up shapes.

## Adding a style

1. Write `Mirrie.Core/Styles/<Name>Rules.h` and `.cpp` with a class that derives from `StyleRules`. All chance comes from
   `SeededRandom` with the seed that the constructor gets.
2. Add an entry to `StyleId` and to the table in `StyleCatalog.cpp`. Menus, settings, `render.ps1` and the tests know the
   style from then on.
3. Use an existing source shader if possible. A new one goes to `shaders/` and into the table in `PictureSource.cpp`.
4. Look at it, with different seeds and songs:

   ```powershell
   powershell -ExecutionPolicy Bypass -File render.ps1 -Style <Name> -Song song.wav -Seed 7
   ```

## Rules for all of them

- No squares: whatever tears or hangs has soft, winding edges.
- Glow, rays, streaks and particles belong to every style. Its rules only say how much and when.
- React to `beat` only as far as `beatConfidence` allows it, otherwise to the strokes.
- Nothing jumps. A cut to another shot has to melt into the feedback.
- "Trip" changes distortion, disturbance and speed. `FlashGuard` always stays the last stage.
- The tests let every style run for minutes with silence, loud music and noise. The picture must neither turn white,
  black or gray nor stand still.
