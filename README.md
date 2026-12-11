# Bobbycar mit Hoverboard-Komponenten

Umbau eines Bobbycars (oder einer fahrenden Bierkiste) mit zwei Hoverboard-Nabenmotoren, den originalen Hoverboard-Steuerplatinen und einem Drehgasgriff mit Vor-/Rückwärts- und 3-Stufen-Schalter. Akku: 2 x Einhell Power X-Change 18 V in Reihe (36 V).

## Inhalt

| Ordner | Was |
|---|---|
| `docs/projekt-uebersicht.md` | Ziel, Hardware, Weg A/B, Sicherheit, Arbeiten mit Claude, nächste Schritte (hier anfangen) |
| `docs/pin-tabelle-iB-2018-REV1.0.md` | Alle Messungen, Pins, Flash-Methode und Erkenntnisse zur Platine iB-2018-REV1.0 (GD32F130C8T6) |
| `firmware/throttle/` | Gas-Logik in C: Filter, Totzone, Rampen, Fahrstufen, Rückwärts, Notabschaltung bei Signalverlust, mit Tests |
| `CLAUDE.md` | Regeln: keine Geheimnisse, keine persönlichen Daten |
| `firmware/esp32-controller/` | ESP32-Sketch: Gasgriff + Schalter -> beide Platinen per uartBus, mit PC-Test |
| `tools/esp32-sim/` | Simulator der ESP32-Handy-Seite am Mac (gleiche Gas-Logik, optional echte Platinen über USB-Adapter) |
| `tools/bridge/` | Bridge für den USB-TTL-Adapter: Weboberfläche im Browser plus Datei-Schnittstelle (für Claude) |

## Gas-Logik testen (am PC)

```
cd firmware/throttle
cc -std=c99 -Wall -o test_throttle test_throttle.c throttle.c && ./test_throttle
```

## Bridge starten (macOS, nur Python-Standardbibliothek)

```
python3 tools/bridge/bridge.py
```

Öffnet `http://localhost:8765`. Adapter wird automatisch gesucht (`/dev/cu.usbserial-*`), 19200 Baud. Vorher ein laufendes `screen` beenden. Not-Aus ist immer das Netzteil.

## Stand

Siehe Abschnitt 10 und 11 in `docs/pin-tabelle-iB-2018-REV1.0.md`.
