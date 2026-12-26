#!/usr/bin/env bash
# Run: bash build.sh [output_directory]   (Linux / Bash, avr-gcc 7.3.0 and Arduino AVR Boards 1.8.8)
set -eu
ROOT="$(cd "$(dirname "$0")" && pwd)"
: "${ARDUINO_AVR:?Set ARDUINO_AVR to the Arduino AVR Boards package directory, e.g. 1.8.8. Set PATH to include avr-gcc.}"
export LC_ALL=C
CORE="$ARDUINO_AVR/cores/arduino"
VARIANT="$ARDUINO_AVR/variants/leonardo"
SRC="$ROOT/TEAC6251_v13/TEAC6251_v13.ino"
OUT="${1:-$ROOT/build}"
mkdir -p "$OUT"
OUT="$(realpath "$OUT")"
NAME="$(basename "$SRC" .ino)"
APP="$OUT/$NAME"
LIB="$OUT/core"
mkdir -p "$LIB"
CFLAGS=(-Os -g -flto -mmcu=atmega32u4 -ffunction-sections -fdata-sections -DF_CPU=16000000L -DARDUINO=10819 -DARDUINO_AVR_LEONARDO -DARDUINO_ARCH_AVR -DUSB_VID=0x2341 -DUSB_PID=0x8036 '-DUSB_MANUFACTURER="Arduino LLC"' '-DUSB_PRODUCT="Arduino Leonardo"' "-I$CORE" "-I$VARIANT" "-I$ARDUINO_AVR/libraries/EEPROM/src")
CXXFLAGS=(-std=gnu++11 -fno-exceptions -fno-threadsafe-statics)
(
  tmpdir="$(mktemp -d "$OUT/libXXXXXXXX")"
  trap 'rm -rf "$tmpdir"' EXIT
  for f in "$CORE"/*.S "$CORE"/*.c "$CORE"/*.cpp; do
    case "$f" in
      *.cpp) comp=(avr-g++ "${CXXFLAGS[@]}");;
      *.c) comp=(avr-gcc -std=gnu11 -fno-fat-lto-objects);;
      *.S) comp=(avr-gcc -x assembler-with-cpp);;
    esac
    "${comp[@]}" "${CFLAGS[@]}" -c "$f" -o "$tmpdir/$(basename "$f").o"
    avr-gcc-ar rcs "$tmpdir/core.a" "$tmpdir/$(basename "$f").o"
  done
  mv "$tmpdir/core.a" "$LIB/core.a"
)
avr-g++ -x c++ "${CXXFLAGS[@]}" "${CFLAGS[@]}" -Wall -Wextra -c "$SRC" -o "$APP.ino.o"
avr-gcc -Os -g -flto -fuse-linker-plugin -Wl,--gc-sections -mmcu=atmega32u4 -o "$APP.elf" "$APP.ino.o" "$LIB/core.a" -lm
avr-objcopy -O ihex -R .eeprom "$APP.elf" "$APP.hex"
avr-objcopy -O binary -R .eeprom --gap-fill=0xff --pad-to=0x8000 "$APP.elf" "$APP.bin"
test "$(stat -c %s "$APP.bin")" -eq 32768
avr-size -C --mcu=atmega32u4 "$APP.elf"
sha256sum "$APP.hex" "$APP.bin"
