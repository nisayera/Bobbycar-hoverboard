# Bobbycar mit Hoverboard-Antrieb

Ein Bobbycar (oder eine fahrende Bierkiste) mit zwei Hoverboard-Nabenmotoren. Die **originalen Hoverboard-Platinen** bleiben drin und bekommen eine fertige Firmware, ein **ESP32** liest einen **Drehgasgriff mit Vor/Rück- und 3-Stufen-Schalter** und schickt die Sollwerte an beide Platinen. Über das Handy (eigenes WLAN des ESP32) sieht man Spannung, Strom und Geschwindigkeit und kann Leistung, Rampen und Totzone einstellen.

```
 Gasgriff + Schalter ──► ESP32 ──UART 19200 Baud──► Platine #0 ──► Motor links
 Lagesensor (optional) ─►  │          (uartBus)    └► Platine #1 ──► Motor rechts
                          └── WLAN "Bobbycar" ──► Handy-Seite (Anzeige + Einstellungen)
```

Optional gibt es eine **Wheelie-Kontrolle** mit Lagesensor MPU-6050: Sie verhindert, dass die Front beim Gasgeben abhebt, oder hält einen Wheelie auf einem einstellbaren Winkel.

> ⚠️ **Sicherheit:** Hoverboard-Motoren haben viel Drehmoment, Akkus liefern hohe Ströme. Erste Tests immer mit aufgebocktem Fahrzeug bzw. festgelegtem Motor und einem **Labornetzteil mit ca. 2 A Strombegrenzung**. Not-Aus ist das Netzteil. Ein Bobbycar mit diesem Antrieb braucht eine **mechanische Bremse**. Nachbau auf eigene Gefahr.

## Stand

| Teil | Stand |
|---|---|
| Platinen iB-2018-REV1.0 identifiziert (RoboDurden Layout **Gen2.1.4**) | ✅ |
| Fertige Firmware `uartBus #0/#1` geflasht, beide Motoren gemeinsam am Netzteil gefahren | ✅ |
| Gas-Logik (Filter, Totzone, Rampen, Stufen, Notabschaltung) | ✅ am PC getestet (23 Tests) |
| ESP32-Sketch mit Handy-Seite | ✅ am PC getestet (Attrappen), Simulator steuert echte Platinen |
| Platinen-Updates über den ESP32 (SWD, Handy-Seite) | ✅ am PC gegen simulierten GD32 getestet, ✅ an echter Platine benutzt (23.12.) |
| Wheelie-Kontrolle (Lagesensor MPU-6050): Verhindern + Halten | ✅ am PC getestet (Logik mit Physik-Modell, Sketch mit Sensor-Attrappe), ⏳ am echten Fahrzeug ungetestet |
| Beide Motoren am Netzteil mit ESP32 und gebrücktem J1 ([J1-Variante](docs/2-platinen-flashen.md#28-j1-dauerhaft-gebrückt)) | ✅ (23.12.) |
| Schutz vor Rückspeisung (Bremschopper) | ⏳ geplant |
| Mechanik (Rahmen, Lenkung, Bremse), Akku im Fahrzeug | ⏳ offen |

## Nachbau-Anleitung

Der Reihe nach durcharbeiten:

1. [Stückliste](docs/1-stueckliste.md) – was du brauchst
2. [Platinen flashen](docs/2-platinen-flashen.md) – Platine erkennen, entsperren, Firmware `uartBus #0` / `#1` aufspielen
3. [Verdrahtung](docs/3-verdrahtung.md) – Gasgriff, Schalter, ESP32, Platinen, Stromversorgung
4. [ESP32 einrichten](docs/4-esp32-einrichten.md) – Sketch hochladen, WLAN, Handy-Seite
5. [Inbetriebnahme](docs/5-inbetriebnahme.md) – erster Test, Gasgriff kalibrieren, Motorrichtung, Fehlersuche
6. [Wheelie-Kontrolle](docs/6-wheelie-kontrolle.md) – optional: Lagesensor anschließen, Wheelie verhindern oder halten
7. [Gehäuse](docs/7-gehaeuse.md) – 3D-gedruckte Gehäuse für die Platinen und den ESP32
8. [Lenkeradapter](docs/8-lenkeradapter.md) – 3D-gedruckter Adapter für Lenker am Bobbycar

Ohne Hardware ausprobieren: [ESP32-Simulator](tools/README.md#esp32-simulator) zeigt die Handy-Seite am PC.

## Ordnerstruktur

```
docs/                      Nachbau-Anleitung (Schritt 1-5) und Protokoll
  referenz/                Alle Messungen zur Platine iB-2018-REV1.0 (Pins, Flashen, Fallen)
  entwicklung/             Projekt-Tagebuch: wie es dazu kam, verworfene Wege
firmware/
  throttle/                Gas-Logik in C (hardwareunabhängig) + Tests
  wheelie/                 Wheelie-Kontrolle in C (hardwareunabhängig) + Tests
  swdflash/                Platinen per SWD flashen (vom ESP32) + Tests gegen simulierten GD32
  esp32-controller/        Arduino-Sketch für den ESP32 (+ Kopien von Gas-Logik/Wheelie/SWD-Flasher, PC-Test)
tools/
  bridge/                  USB-TTL-Adapter im Browser (serielle Konsole, Fahrmodus zum Testen)
  esp32-sim/               ESP32-Simulator am PC, optional mit echten Platinen
  check-privacy.sh         Prüft vor dem Commit auf Passwörter/persönliche Daten
  run-tests.sh             Alle PC-Tests auf einmal
```

## Tests am PC

Braucht nur `gcc`/`g++` (macOS: Xcode Command Line Tools, Linux: `build-essential`):

```sh
sh tools/run-tests.sh
```

Das Skript testet die Gas-Logik, die Wheelie-Kontrolle und den ESP32-Sketch (mit Attrappen für WLAN, Webserver und Lagesensor) und prüft, dass die Kopien von `throttle.c/.h` und `wheelie.c/.h` im ESP32-Ordner aktuell sind.

## Grundlage und Dank

- Platinen-Firmware: [RoboDurden/Hoverboard-Firmware-Hack-Gen2.x](https://github.com/RoboDurden/Hoverboard-Firmware-Hack-Gen2.x) (fertige Binaries, Layout-Übersicht) und [RoboDurden/Hoverboard-Firmware-Hack-Gen2.x-GD32](https://github.com/RoboDurden/Hoverboard-Firmware-Hack-Gen2.x-GD32) (Quellcode, GPL-3.0)
- Protokoll `REMOTE_UARTBUS` aus RoboDurdens Firmware, Zusammenfassung in [docs/uartbus-protokoll.md](docs/uartbus-protokoll.md)
- Für Hauptplatinen mit STM32F103 (eine Platine für beide Motoren) gibt es stattdessen [EmanuelFeru/hoverboard-firmware-hack-FOC](https://github.com/EmanuelFeru/hoverboard-firmware-hack-FOC)

## Mitmachen

Vor jedem Commit `sh tools/check-privacy.sh` laufen lassen (Regeln in [CLAUDE.md](CLAUDE.md): keine Passwörter, keine persönlichen Daten oder Pfade).
