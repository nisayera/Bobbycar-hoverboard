#!/bin/sh
# Alle PC-Tests: Gas-Logik, Wheelie-Kontrolle, ESP32-Sketch (mit Attrappen) und Kopie der Gas-Logik im ESP32-Ordner.
# Nutzung:  sh tools/run-tests.sh
set -e
cd "$(dirname "$0")/.." || exit 1
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

echo "== Kopien von Gas-Logik und Wheelie-Kontrolle im ESP32-Ordner"
for f in throttle/throttle.c throttle/throttle.h wheelie/wheelie.c wheelie/wheelie.h; do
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

echo "== ESP32-Sketch (firmware/esp32-controller/pc-test)"
c++ -std=c++17 -Ifirmware/esp32-controller/pc-test -c firmware/esp32-controller/pc-test/test_controller.cpp -o "$tmp/m.o"
cc -std=c99 -c firmware/esp32-controller/throttle.c -o "$tmp/th.o"
cc -std=c99 -c firmware/esp32-controller/wheelie.c -o "$tmp/wh.o"
c++ "$tmp/m.o" "$tmp/th.o" "$tmp/wh.o" -lm -o "$tmp/test_controller"
"$tmp/test_controller" > "$tmp/out2" || { cat "$tmp/out2"; exit 1; }
tail -1 "$tmp/out2"
