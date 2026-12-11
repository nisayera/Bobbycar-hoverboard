# ESP32-Controller

Liest Gasgriff, Vor/Rück- und 3-Stufen-Schalter und steuert zwei Hoverboard-Platinen (Gen2.1.4, Firmware `hoverboard 2.1.4 single uartBus #0/#1`) über eine gemeinsame UART-Leitung (19200 Baud).

## Arduino IDE
1. Boardverwalter: Paket "esp32" von Espressif installieren, Board "ESP32 Dev Module".
2. Ordner `esp32-controller` öffnen (enthält `throttle.h`/`throttle.c`, Kopie aus `firmware/throttle` – bei Änderungen dort mitkopieren).
3. Hochladen, Seriellen Monitor auf 115200 Baud: Statuszeile alle 0,5 s.

## Verdrahtung
Siehe Kopf von `esp32-controller.ino`. Kurz:

| ESP32 | Ziel |
|---|---|
| 5V/VIN | Gasgriff rot (+5 V) |
| GND | Gasgriff schwarz, Schalter-Masse (gelb, violett), GND beider Platinen |
| GPIO34 | Gas-Signal grün über Teiler 10 kΩ / 10 kΩ (Mitte an GPIO34, unten an GND) |
| GPIO25 | Rückwärts (blau) |
| GPIO26 / GPIO27 | Stufe braun / weiß |
| GPIO17 (TX2) | RX von Platine #0 und #1 |
| GPIO16 (RX2) | TX von Platine #0 (TX von #1 frei lassen) |

Später im Fahrzeug: ESP32 über einen DC-DC-Wandler (36 V -> 5 V) versorgen.

## Test am PC (ohne Hardware)
```
cd pc-test
g++ -std=c++17 -I. -c test_controller.cpp -o m.o && gcc -std=c99 -c ../throttle.c -o th.o && g++ m.o th.o -o t && ./t
```
