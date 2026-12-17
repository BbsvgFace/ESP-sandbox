#!/bin/sh
# Builds Doom and flashes it with its game data.  PORT=COM7 sh tools/flash_doom.sh  for another port.
set -e
cd "$(dirname "$0")/.." && . tools/env.sh && sh tools/get_wad.sh && build doom_s3
"$ESPTOOL" --chip esp32s3 --port "$PORT" --baud 921600 write-flash 0x0 build/doom_s3/doom_s3.ino.bootloader.bin 0x8000 build/doom_s3/doom_s3.ino.partitions.bin 0xe000 "$BOOT_APP0" 0x10000 build/doom_s3/doom_s3.ino.bin 0x310000 build/doom1.wad
