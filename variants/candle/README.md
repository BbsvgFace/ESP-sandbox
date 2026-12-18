# Candle eyes for ESP32-S3

This folder adds a visual variant to `BbsvgFace/ESP-sandbox`. Open [preview.html](preview.html) locally in a browser after downloading it. The single file contains the same C++ rasterizer compiled to WebAssembly. No server, board or network connection is needed. Drag on the black display to steer the gaze. Pick a split swatch to set both colors. Select **Cycle moods** to run through all eleven expressions.

## Handoff for the integration AI

Use branch `variant/circle-candle` and start with `variants/candle/candle.h`, `glance.h`, `colors.json` and `adapter.h`. The tested base is `f75f1d9`. Keep the current face available. Use the adapter in a separate build or behind a renderer choice. Keep the existing brain, BLE commands, display driver, chat helpers, game inputs and partition map. The supplied staging script demonstrates the complete alternate build. It does not upload firmware or deploy the phone page.

Run from the repository root with Node, Arduino CLI, ESP32 Arduino 3.3.x and LovyanGFX available.

```sh
node variants/candle/stage.mjs
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=custom --jobs 6 --build-path build/esp32 build/candle_pet
```

- The script generates `build/candle_pet/candle_pet.ino` with the original sketch logic and a separate `build/candle_phone/index.html` with 13 swatches. Those generated folders are disposable. Re-run the script after changes. The normal repo flash script still targets the original pet.
- To try a color using the existing BLE text protocol, send `@look junebug`. To return to the linked combination send `@look candle` and `@pupil round` on separate lines. Other pupil commands are `cat`, `acorn` and `dot`. The original eight color indices are preserved. An existing saved look wins on boot. A fresh installation defaults to Candle.
- The preview is eyes only. The alternate sketch keeps the original clock, status and chat overlays. Weather data is untouched. The original face's weather particles, tear drops, hearts and status glyphs are omitted so expressions read through eye movement. For the chat pose the preview shows the eye placement without drawing a conversation.
- Keep one `candle::Face` in static storage. Its coverage buffer uses about 5 KiB. Call `draw` once per frame with a writable 320 × 240 buffer. It clears the frame to black and writes big-endian RGB565 for the existing LovyanGFX sprite and `tftPushAsync`. Draw any foreground overlays afterward. No per-frame heap allocations or delays are required.
- `candle::Input` accepts 24-bit RGB for `shell` and `light`, so the integrating app can supply any pair. Game gaze uses `steer` with `x` and `y` clamped to ±1, positive right and down. Forced gaze suppresses blinks. Use `chat` for the left-side layout and `talking` for a gentle pulse.

```cpp
#include "candle.h"
static candle::Face eyes;
static candle::Input state;

void renderEyes(uint16_t *sprite, uint32_t now) {
  state.shape = candle::Circle;
  state.mood = candle::Rest;
  eyes.draw(sprite, now, state);
}
```

## Visual reference

The [Circle Candle swatch](https://creature.company/eyes?swatch=circle-candle) informed the default two-color palette, asymmetric outlines and curved lids. The supplied screen recording informed the other four pairs and the initial 4.2 seconds of idle movement. The eye centers and radii in `glance.h` were measured at 100 ms intervals from 18.8–23.0 seconds. Cubic interpolation, a separate closing lid and procedural idle motion keep the eyes moving between samples. The eleven mood poses are interpretations for this pet. The implementation does not ship the recording or the site's scripts.

| Name | Outer eye | Pupil | Reference |
| --- | --- | --- | --- |
| Candle | #96394A | #F8FBBA | Linked swatch |
| Doorbell | #BCBCBC | #D21C08 | 0 s |
| Dragonfruit | #A5004F | #CDFF17 | 12.5 s |
| Junebug | #21F56F | #3108A7 | 20 s |
| Snowball | #FDFDFD | #5D73ED | 27 s |

The other options are Classic, Mint, Berry, Ember, Lilac, Sunny, Ghost and Ocean. Colors are approximate because the recording is compressed and the screen uses RGB565. The browser is a software preview. Panel color, frame pacing and actual board performance need a hardware check.

## Rebuild and test the preview

Use Zig 0.14.1 and Node. Run these commands at the repository root. The first command regenerates the combined palette list from the pet and `colors.json`.

```sh
node variants/candle/stage.mjs
zig c++ -target wasm32-freestanding -std=c++17 -O3 -nostdlib -fno-exceptions -fno-rtti -c variants/candle/preview/bridge.cpp -o build/bridge.o
zig wasm-ld --no-entry --export=frame --allow-undefined --strip-all build/bridge.o -o build/candle.wasm
node variants/candle/preview/check.mjs
node variants/candle/preview/embed.mjs
```

Use `node variants/candle/preview/check.mjs --sheet` to save all eleven poses and the chat position in `build/sheet.bmp`. The checks exercise the actual RGB565 data, including clock rollover, gaze direction, blink timing and frame bounds.
