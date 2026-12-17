# Shared by the other scripts: finds the tools that Arduino IDE already installed (Git Bash on Windows).
A="$(cygpath "$LOCALAPPDATA")"
CLI="$(command -v arduino-cli || echo "$A/Programs/arduino-ide/resources/app/lib/backend/resources/arduino-cli.exe")"
ESPTOOL="$(find "$A/Arduino15/packages/esp32/tools/esptool_py" -name esptool.exe | sort | tail -1)"
BOOT_APP0="$(find "$A/Arduino15/packages/esp32/hardware/esp32" -name boot_app0.bin | sort | tail -1)"
FQBN=esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=custom
PORT="${PORT:-COM5}"
build() { "$CLI" compile --fqbn "$FQBN" --output-dir "build/$1" "$1"; }
