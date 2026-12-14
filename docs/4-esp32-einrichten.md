# 4. ESP32 einrichten

## Hochladen

1. [Arduino IDE](https://www.arduino.cc/en/software) installieren.
2. Boardverwalter: Paket **"esp32" von Espressif** installieren, Board **"ESP32 Dev Module"** wählen.
3. Den Ordner [`firmware/esp32-controller/`](../firmware/esp32-controller/) öffnen (`esp32-controller.ino`). Im selben Ordner liegen `webpage.h`, `throttle.h`, `throttle.c`, `wheelie.h`, `wheelie.c`, `swdflash.h` und `swdflash.c` – die werden automatisch mitkompiliert.

**Am einfachsten: Flash-Webseite.** Auf der Projekt-Webseite (GitHub Pages, Ordner [`docs/flash/`](flash/index.html)) den ESP32 per USB in Chrome oder Edge flashen, ohne Arduino IDE und ohne Installation. Dort liegen auch die Platinen-Dateien `uartBus #0/#1` zum Herunterladen. Die Einstellungen im ESP32 bleiben erhalten. Neue Firmware dafür bauen: `sh tools/update-flash-site.sh` (siehe Skript).

**Ohne Arduino IDE (esptool-js):** Eine fertige Datei für Adresse 0x0 lässt sich in Chrome mit [esptool-js](https://espressif.github.io/esptool-js/) aufspielen (Baudrate 460800, Flash Address 0x0, "Erase all" nicht anhaken). So bleiben die Einstellungen erhalten. Keine zusätzlichen Bibliotheken nötig.
4. Hochladen, seriellen Monitor auf **115200 Baud** stellen.

Beim Start erscheint im seriellen Monitor u. a.:

```
WLAN "Bobbycar" aktiv, Passwort: bobby-XXXXXX, Seite: http://192.168.4.1
Lagesensor MPU-6050: nicht gefunden, Wheelie-Kontrolle aus
esp32-controller gestartet: Gas erst loslassen, dann Freigabe nach 0,5 s
```

Danach alle 0,5 s eine Statuszeile, z. B. `RUN gas_adc=520 stufe=2 rueck=0 soll=0 | #0 31.0V 0.10A v=0.00 | wheelie AUS 0.0 Grad`.

**Update von einer älteren Version:** Die gespeicherten Einstellungen (Stufen, Rampen, Kalibrierung, WLAN-Passwort, Wheelie-Einstellungen) werden übernommen. Die Wheelie-Kontrolle bzw. der Modus Halten startet ausgeschaltet.

## Handy-Seite

- Mit dem WLAN **"Bobbycar"** verbinden. Das Start-Passwort `bobby-XXXXXX` wird aus der Chip-Nummer gebildet und steht im seriellen Monitor. Auf der Seite kann ein eigenes Passwort gesetzt werden (gilt nach Neustart).
- Im Browser **http://192.168.4.1** öffnen.
- **Anzeige:** Tacho, Akkuspannung, Strom, Stufe, Richtung, Sollwert, Gas-Rohwert.
- **Einstellungen:** Leistung der 3 Stufen (Standard 50/75/100 %), Rückwärts-Maximum (50 %), Anfahrrampe (1,5 s), Bremsrampe (0,8 s), Totzone (5 %), Motor #0/#1 umkehren, Wheelie-Kontrolle ([Schritt 6](6-wheelie-kontrolle.md)), Gasgriff kalibrieren, Werkseinstellungen.
- Einstellungen werden im ESP32 gespeichert und **nur im Stillstand** übernommen.
- Fahren übers Handy gibt es absichtlich nicht.

## Pins ändern

Die Pins stehen oben in `esp32-controller.ino` (`#define PIN_THROTTLE 34` usw.). Für das Gas-Signal einen ADC1-Pin nehmen (GPIO32-39), ADC2 funktioniert nicht, solange das WLAN läuft.

## Gas-Logik ändern

Die Gas-Logik wird in [`firmware/throttle/`](../firmware/throttle/) entwickelt und getestet. Der ESP32-Ordner enthält eine **Kopie** (die Arduino IDE kompiliert nur Dateien im Sketch-Ordner). Nach Änderungen kopieren:

```sh
cp firmware/throttle/throttle.[ch] firmware/esp32-controller/
cp firmware/wheelie/wheelie.[ch] firmware/esp32-controller/     # gilt genauso für die Wheelie-Kontrolle
sh tools/run-tests.sh
```

`run-tests.sh` meldet einen Fehler, wenn die Kopie veraltet ist.

## Was die Gas-Logik macht

| Funktion | Verhalten |
|---|---|
| Startsperre | Nach dem Einschalten und nach jedem Fehler muss das Gas 0,5 s im Leerlauf sein, sonst bleibt der Sollwert 0 |
| Signalverlust | Gas-Rohwert unter ca. 60 % des Leerlaufs oder über Vollgas + 400 (Kabel ab, Kurzschluss) → **sofort 0** |
| Filter + Totzone | Glättung über ca. 8 Messwerte, 5 % Totzone am Anfang |
| Rampen | Hoch 0 → 100 % in 1,5 s, runter in 0,8 s |
| Fahrstufen | Maximal 50/75/100 %, jederzeit umschaltbar |
| Rückwärts | Maximal 50 %, Richtungswechsel nur im Stillstand |
| Schalter | Entprellt (50 ms) |
| ESP32-Ausfall | Bekommen die Platinen 500 ms lang keinen Befehl, stoppen sie von selbst |
| Wheelie-Kontrolle (optional) | Verhindern: Front hoch → vorwärts weniger Leistung. Halten: Front auf Zielwinkel regeln, Gas bleibt Obergrenze. Umgekippt → 0. Details in [Schritt 6](6-wheelie-kontrolle.md) |

Weiter mit [5. Inbetriebnahme](5-inbetriebnahme.md).
