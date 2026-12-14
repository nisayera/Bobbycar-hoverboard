#!/bin/sh
# Alle PC-Tests: Gas-Logik, Wheelie-Kontrolle, SWD-Flasher, ESP32-Sketch (mit Attrappen) und Kopie der Gas-Logik im ESP32-Ordner.
# Nutzung:  sh tools/run-tests.sh
set -e
cd "$(dirname "$0")/.." || exit 1
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

echo "== Kopien von Gas-Logik, Wheelie-Kontrolle und SWD-Flasher im ESP32-Ordner"
for f in throttle/throttle.c throttle/throttle.h wheelie/wheelie.c wheelie/wheelie.h swdflash/swdflash.c swdflash/swdflash.h; do
  if ! cmp -s "firmware/$f" "firmware/esp32-controller/$(basename "$f")"; then
    echo "!! firmware/esp32-controller/$(basename "$f") ist veraltet. Aktualisieren mit:"
    echo "   cp firmware/$(dirname "$f")/$(dirname "$f").[ch] firmware/esp32-controller/"
    exit 1
  fi
done
echo "ok"

echo "== Gas-Logik (firmware/throttle)"
cc -std=c99 -Wall -o "$tmp/test_throttle" firmware/throttle/test_throttle.c firmware/throttle/throttle.c
"$tmp/test_throttle" > "$tmp/out1" || { cat "$tmp/out1"; exit 1; }
tail -1 "$tmp/out1"

echo "== Wheelie-Kontrolle (firmware/wheelie)"
cc -std=c99 -Wall -o "$tmp/test_wheelie" firmware/wheelie/test_wheelie.c firmware/wheelie/wheelie.c -lm
"$tmp/test_wheelie" > "$tmp/out3" || { cat "$tmp/out3"; exit 1; }
tail -1 "$tmp/out3"

echo "== SWD-Flasher (firmware/swdflash, gegen simulierten GD32)"
cc -std=c99 -Wall -o "$tmp/test_swdflash" firmware/swdflash/test_swdflash.c firmware/swdflash/swdflash.c firmware/swdflash/swd_sim.c
"$tmp/test_swdflash" > "$tmp/out4" || { cat "$tmp/out4"; exit 1; }
tail -1 "$tmp/out4"

echo "== ESP32-Sketch (firmware/esp32-controller/pc-test)"
c++ -std=c++17 -Ifirmware/esp32-controller/pc-test -c firmware/esp32-controller/pc-test/test_controller.cpp -o "$tmp/m.o"
cc -std=c99 -c firmware/esp32-controller/throttle.c -o "$tmp/th.o"
cc -std=c99 -c firmware/esp32-controller/wheelie.c -o "$tmp/wh.o"
cc -std=c99 -c firmware/esp32-controller/swdflash.c -o "$tmp/swd.o"
cc -std=c99 -c firmware/swdflash/swd_sim.c -o "$tmp/swdsim.o"
c++ "$tmp/m.o" "$tmp/th.o" "$tmp/wh.o" "$tmp/swd.o" "$tmp/swdsim.o" -lm -o "$tmp/test_controller"
"$tmp/test_controller" > "$tmp/out2" || { cat "$tmp/out2"; exit 1; }
tail -1 "$tmp/out2"
c++ -std=c++17 -Ifirmware/esp32-controller/pc-test -c firmware/esp32-controller/pc-test/test_ohne_taster.cpp -o "$tmp/m2.o"
c++ "$tmp/m2.o" "$tmp/th.o" "$tmp/wh.o" "$tmp/swd.o" "$tmp/swdsim.o" -lm -o "$tmp/test_ohne_taster"
"$tmp/test_ohne_taster" > "$tmp/out2b" || { cat "$tmp/out2b"; exit 1; }
tail -1 "$tmp/out2b"
