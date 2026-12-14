#!/bin/sh
# Kopiert eine frische PlatformIO-Firmware in die Flash-Webseite (docs/flash/firmware/) und
# schreibt die Pruefsummen. Danach docs/flash/index.html (Datum, MD5) von Hand anpassen.
# Aufruf: sh tools/update-flash-site.sh <PlatformIO-Projekt>   (Standard: /tmp/pio)
set -e
cd "$(dirname "$0")/.."
PIO="${1:-/tmp/pio}"; B="$PIO/.pio/build/esp32dev"; D=docs/flash/firmware
APP0="$(find "$HOME/.platformio/packages" -name boot_app0.bin | head -1)"
[ -f "$B/firmware.bin" ] || { echo "Kein Build in $B. Erst 'pio run' ausfuehren."; exit 1; }
cp "$B/bootloader.bin" "$B/partitions.bin" "$B/firmware.bin" "$APP0" "$D/"
python3 -m esptool --chip esp32 merge-bin -o "$D/bobbycar-esp32-komplett.bin" --flash-mode dio --flash-size 4MB \
  0x1000 "$D/bootloader.bin" 0x8000 "$D/partitions.bin" 0xe000 "$D/boot_app0.bin" 0x10000 "$D/firmware.bin"
( cd docs/flash && md5sum firmware/firmware.bin firmware/bobbycar-esp32-komplett.bin boards/*.bin )
