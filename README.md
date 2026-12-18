# ESP-sandbox

Projects for an ESP32-S3 (N16R8) board with an ILI9341 320x240 SPI display and an analog joystick.

## Wiring

| Part | Pin | ESP32-S3 |
|---|---|---|
| Display | VCC / GND | 3.3V / GND |
| Display | CS | 15 |
| Display | RESET | RST |
| Display | DC | 2 |
| Display | SDI (MOSI) | 13 |
| Display | SCK | 14 |
| Display | LED | 21 |
| Display | SDO (MISO) | 12 |
| Joystick | VRx / VRy / SW | 47 / 48 / 45 |
| Joystick | +5V / GND | 3.3V / GND |

The display's RESET goes to the board's RST pin, so the display resets with the board.

GPIO 47 and 48 have no ADC, so the stick is read as low / centre / high on each axis.

## doom_s3

Doom, running from flash at about 26 fps. The game code is the Chocolate Doom code in
[kilograham/rp2040-doom](https://github.com/kilograham/rp2040-doom) with the PC layer replaced by
`doom_s3.ino` (display, input) and `src/i_s3.c`. Licensed GPL-2.0, see `doom_s3/COPYING.md`.

Stick: move and turn. Press: fire / select. Walking into a door opens it. BOOT button: menu;
hold it for 2 seconds to go back to the desk pet. No sound.

## desk_pet

A desk pet whose whole screen is its face: two big Lil Guy style eyes, with chat bubbles. Talk to it from your phone over Bluetooth:
the phone turns your speech into text and the pet answers on its screen. It starts first whenever the
board powers up; say "play Doom" to switch to Doom, and press RESET to come back.

Its moods are inspired by [SukunDev/ESP32-Pet-Robot](https://github.com/SukunDev/ESP32-Pet-Robot)
and FluxGarage RoboEyes; the look follows Lil Guy (lilguy.net). The drawing code is original. Drawing uses [LovyanGFX](https://github.com/lovyan03/LovyanGFX).

**Phone:** open https://desk-pet-one.vercel.app in Chrome on Android, tap Connect, choose DeskPet,
then tap to talk. On iPhone use the free Bluefy browser. Any "BLE UART" app also works: send text lines.
The page is `docs/index.html`; the Vercel project `desk-pet` deploys it from `main` on every push.

**What it understands** (keyword matching, no AI): hello, jokes, the time and date, timers and reminders
("remind me in 10 minutes to stretch"), its name and yours ("call you Bolt", "my name is Sam"),
feeding, playing, how it feels, good night / wake up, coin and dice, and "play Doom".

**Joystick:** press = stroke it, left = feed, right = games, up = how it feels, down = nap / wake.
**BOOT button:** start Doom. In Doom, hold BOOT for 2 seconds to come back.

Eleven moods show in its eyes: lids, pupil size and position, ^ ^ smiles, heart pupils, tears, a glowing
purple half-lidded look when sleepy or angry, and closed eyes with Zs when asleep. It blinks and looks
around, and its eyes move beside the chat bubbles when you talk. `tools/pet_moods.ps1` captures them all.

**Games:** Snake, and Follow the eyes (Muffin looks in a sequence of directions; copy it with the stick).
Open them with the joystick (right), or say "play a game" or "play snake". High scores are remembered.

**Face styles:** Candle (default; from variants/candle, measured from Lil Guy recordings, with sparkles,
bubbles, tears, hearts and thinking dots) or Classic. Switch in the phone page settings or say "candle eyes" / "classic face".

**Looks:** fourteen eye colours and four pupil shapes, from the phone page settings or by voice
("make your eyes mint", "cat eyes").

**Wi-Fi:** join Wi-Fi and share a rough location from the phone page settings. Muffin then keeps internet
time, fetches the weather from Open-Meteo every 20 minutes, shows rain or snow behind its eyes, answers
"what's the weather", and greets you with the forecast in the morning. It sleeps from 22:00 to 7:00.

It gets hungry, bored and tired over time, dozes off after 5 minutes alone, and remembers its name,
your name and its needs across restarts.

## Build and flash

Needs Arduino IDE with the esp32 core (3.3.x), the LovyanGFX library, and Git Bash on Windows.

    sh tools/flash.sh all     # pet + Doom + Doom's game data, first time
    sh tools/flash.sh pet     # just the pet
    sh tools/flash.sh doom    # just Doom

`PORT=COM7 sh tools/flash.sh pet` for another port. `tools/pet_test.ps1` talks to the pet over USB
and saves real screenshots into `shots/`.
