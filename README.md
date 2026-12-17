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

GPIO 47 and 48 have no ADC, so the stick is read as low / centre / high on each axis.

## doom_s3

Doom, running from flash at about 26 fps. The game code is the Chocolate Doom code in
[kilograham/rp2040-doom](https://github.com/kilograham/rp2040-doom) with the PC layer replaced by
`doom_s3.ino` (display, input) and `src/i_s3.c`. Licensed GPL-2.0, see `doom_s3/COPYING.md`.

Stick: move and turn. Press: fire / select. Walking into a door opens it. BOOT button: menu. No sound.

## Build and flash

Needs Arduino IDE with the esp32 core (3.3.x), and Git Bash on Windows.

    sh tools/flash_doom.sh
