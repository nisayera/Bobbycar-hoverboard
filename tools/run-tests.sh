#!/bin/sh
# Alle PC-Tests: Gas-Logik, ESP32-Sketch (mit Attrappen) und Kopie der Gas-Logik im ESP32-Ordner.
# Nutzung:  sh tools/run-tests.sh
set -e
cd "$(dirname "$0")/.." || exit 1
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

echo "== Kopie der Gas-Logik im ESP32-Ordner"
for f in throttle.c throttle.h; do
  if ! cmp -s "firmware/throttle/$f" "firmware/esp32-controller/$f"; then
    echo "!! firmware/esp32-controller/$f ist veraltet. Aktualisieren mit:"
    echo "   cp firmware/throttle/throttle.[ch] firmware/esp32-controller/"
    exit 1
  fi
done
echo "ok"

echo "== Gas-Logik (firmware/throttle)"
cc -std=c99 -Wall -o "$tmp/test_throttle" firmware/throttle/test_throttle.c firmware/throttle/throttle.c
"$tmp/test_throttle" > "$tmp/out1" || { cat "$tmp/out1"; exit 1; }
tail -1 "$tmp/out1"

echo "== ESP32-Sketch (firmware/esp32-controller/pc-test)"
c++ -std=c++17 -Ifirmware/esp32-controller/pc-test -c firmware/esp32-controller/pc-test/test_controller.cpp -o "$tmp/m.o"
cc -std=c99 -c firmware/esp32-controller/throttle.c -o "$tmp/th.o"
c++ "$tmp/m.o" "$tmp/th.o" -o "$tmp/test_controller"
"$tmp/test_controller" > "$tmp/out2" || { cat "$tmp/out2"; exit 1; }
tail -1 "$tmp/out2"
