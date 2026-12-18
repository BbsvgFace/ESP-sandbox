# Candle eyes for ESP32-S3

Open [preview.html](preview.html) locally after downloading it. Select **Play Seaglass** to watch Circle, Dot, Cat and Acorn in the order shown in the second recording. The replay pauses at the end. For manual control, move the pointer over the idle eyes or drag on a touchscreen. Pick a split swatch to set both colors. Select **Cycle moods** to run through all eleven expressions. The preview runs offline and draws SVG paths from the C++ motion engine.

## Vector artwork

- **✦ Effects** is on by default. Happy twinkles, Love blushes as hearts float up, Sad sheds a tear, Asleep blows bubbles and Thinking pulses three dots. Toggle it off for plain eyes. The other six expressions and the Seaglass replay keep their original motion.
- **Save SVG** captures the displayed pose, including visible effects, mid-blink or chat placement. Pause to hold a pose. Remove the black background rectangle for transparency.
- **Save loop** uses your selected expression, palette, pupil and effects setting. Idle runs for 40.9 seconds and the other moods loop for 4.8 seconds at full size. Open the SVG in a browser to see the animation. Some design tools import only the first frame.
- **Expand** fills the browser window and keeps the 4:3 viewBox centered. Press Escape or Close to return. The preview uses the full palette colors. The ESP screen remains limited to 320 × 240 RGB565 and uses the existing antialiased rasterizer.
- For a custom vector renderer, call `eyes.paths(now, state, paint)` once per frame. The callback receives `(const candle::Outline& eye, const candle::Outline& pupil, float opacity)` for the left eye and then the right. Each outline starts at point 0 and uses cubic segments through points 1–3, 4–6, 7–9 and 10–11–0. Clip each pupil to its own outline. The opacity applies only to the pupil.

## In the pet

The renderer is built into the desk pet as the "candle" face style: `desk_pet/candle.h`, `glance.h` and
`motion.h` (moved there from this folder), drawn by `drawCandle()` in `desk_pet/face.h`. Its six palettes
are in `LOOKS` in `desk_pet/brain.h`. `stage.mjs` now only writes `build/palettes.json` for the preview tools.

## Visual reference

The [Circle Candle swatch](https://creature.company/eyes?swatch=circle-candle) informed the default palette and curved lids. The first recording supplied the opening 4.2 seconds of movement in `glance.h` from 18.8–23.0 s. The second supplied the positions, radii and tilts in `motion.h`. The 40.9 s idle loop interpolates measurements every 100 ms, with 600 ms transitions between excerpts. Lids close independently of the gaze. The eleven moods are interpretations for this pet. Neither recording nor the site's scripts are bundled.

| Name | Outer eye | Pupil | Reference |
| --- | --- | --- | --- |
| Candle | #96394A | #F8FBBA | Linked swatch |
| Doorbell | #BCBCBC | #D21C08 | 0 s |
| Dragonfruit | #A5004F | #CDFF17 | 12.5 s |
| Junebug | #21F56F | #3108A7 | 20 s |
| Snowball | #FDFDFD | #5D73ED | 27 s |
| Seaglass | #FAFAFA | #1E8661 | Second recording |

The other options are Classic, Mint, Berry, Ember, Lilac, Sunny, Ghost and Ocean. Colors are approximate because the recording is compressed and the screen uses RGB565. The browser is a software preview. Panel color, frame pacing and actual board performance need a hardware check.

## Comparison with the Seaglass recording

These scores measure overlap of the visible eye area and of the green pupil area separately. Each is the number of shared pixels divided by the number in either mask, summed over the comparison frames. The script skips the frames on the 100 ms sampling grid. A small shift affects the tiny Dot pupil more than a larger pupil.

| Shape | Recording interval | Frames | Eye overlap | Pupil overlap |
| --- | --- | ---: | ---: | ---: |
| Circle | 0–12.8 s | 256 | 95.1% | 92.4% |
| Dot | 17.6–24.6 s | 140 | 96.5% | 75.9% |
| Cat | 26.9–35.2 s | 166 | 96.5% | 91.2% |
| Acorn | 40–45.6 s | 112 | 96.2% | 94.2% |

These results describe the fitted excerpts. The interactive pointer response is an approximation. The preview omits the surrounding swatch gallery, zooms and selection transitions. To repeat the comparison after building, put FFmpeg on PATH or set `FFMPEG` to its executable. Run `node variants/candle/preview/compare.mjs "path/to/Screen Recording 2026-12-18 204221.mp4"` with the unmodified second recording. The script processes it locally.

## Rebuild and test the preview

Use Zig 0.14.1 and Node. Run these commands at the repository root. The first command regenerates the combined palette list from the pet and `colors.json`.

```sh
node variants/candle/stage.mjs
zig c++ -target wasm32-freestanding -std=c++17 -O3 -nostdlib -fno-exceptions -fno-rtti -c variants/candle/preview/bridge.cpp -o build/bridge.o
zig wasm-ld --no-entry --export=frame --export=paths --allow-undefined --strip-all build/bridge.o -o build/candle.wasm
node variants/candle/preview/check.mjs
node variants/candle/preview/embed.mjs
node variants/candle/preview/export.mjs
```

The export script writes every palette and shape as editable stills to `build/svg/poses`, plus eight Candle and Seaglass idle animations to `build/svg/loops`. Open `build/svg/Expressions.svg` for all five animated effects or use the individual Candle loops in `build/svg/expressions`.

Edit `preview/vector.mjs` and run `embed.mjs` to refresh the inline preview code. Use `node variants/candle/preview/check.mjs --sheet` to save all eleven poses and the chat position in `build/sheet.bmp`. The checks exercise the actual RGB565 data, including clock rollover, gaze direction, blink timing and frame bounds.
