#!/bin/sh
# sh tools/flash.sh pet|doom|all     Use PORT=COM7 in front for another port.
# The pet sits in the first app slot and always starts first; Doom sits in the second and is started by the pet.
set -e
cd "$(dirname "$0")/.." && . tools/env.sh
W="${1:-all}"; case "$W" in pet|doom|all) ;; *) echo "use: pet, doom or all"; exit 1;; esac
set --
[ "$W" = doom ] || { build desk_pet; set -- "$@" 0x10000 build/desk_pet/desk_pet.ino.bin; }
[ "$W" = pet ] || { sh tools/get_wad.sh; build doom_s3; set -- "$@" 0xA10000 build/doom_s3/doom_s3.ino.bin; }
[ "$W" = all ] && set -- "$@" 0x0 build/desk_pet/desk_pet.ino.bootloader.bin 0x8000 build/desk_pet/desk_pet.ino.partitions.bin 0x310000 build/doom1.wad
"$ESPTOOL" --chip esp32s3 --port "$PORT" --baud 921600 write-flash "$@" 0xe000 "$BOOT_APP0"
