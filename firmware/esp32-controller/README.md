# ESP32-Controller

Liest Gasgriff, Vor/Rück- und 3-Stufen-Schalter und steuert zwei Hoverboard-Platinen (Gen2.1.4, Firmware `hoverboard 2.1.4 single uartBus #0/#1`) über eine gemeinsame UART-Leitung (19200 Baud).

## Handy-Seite (WLAN)
- Der ESP32 öffnet das WLAN **"Bobbycar"**. Das Start-Passwort wird aus der Chip-Nummer gebildet (`bobby-XXXXXX`) und beim Start im seriellen Monitor (115200 Baud) angezeigt. Auf der Seite kann ein eigenes Passwort gesetzt werden (gilt nach Neustart).
- Seite: `http://192.168.4.1` - Anzeige: Geschwindigkeitswert, Akkuspannung, Strom beider Platinen, Stufe, Richtung, Sollwert, Gas-Rohwert.
- Einstellbar: Leistung der 3 Stufen, Rückwärts-Maximum, Anfahr- und Bremsrampe, Totzone, Motor #0/#1 umkehren, Gasgriff kalibrieren (im Kalibriermodus bekommen die Motoren immer 0), Werkseinstellungen.
- Einstellungen werden im ESP32 gespeichert und **nur im Stillstand** übernommen. Fahren übers Handy gibt es absichtlich nicht.

## Arduino IDE
1. Boardverwalter: Paket "esp32" von Espressif installieren, Board "ESP32 Dev Module".
2. Ordner `esp32-controller` öffnen (enthält `webpage.h` sowie `throttle.h`/`throttle.c` als Kopie aus `firmware/throttle` – bei Änderungen dort mitkopieren).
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
| GPIO18/19, GPIO21/22 | reserviert für späteres Flashen per SWD (#0 DIO/CLK, #1 DIO/CLK) |

Später im Fahrzeug: ESP32 über einen DC-DC-Wandler (36 V -> 5 V) versorgen.

## Test am PC (ohne Hardware)
Ersetzt WLAN, Webserver und Speicher durch Attrappen und prüft Gas-Logik, Frames, Rückmeldung und Einstellseite:
```
cd pc-test
g++ -std=c++17 -I. -c test_controller.cpp -o m.o && gcc -std=c99 -c ../throttle.c -o th.o && g++ m.o th.o -o t && ./t
```
