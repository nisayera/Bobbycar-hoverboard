# ESP32-Controller

Arduino-Sketch: liest Gasgriff, Vor/Rück- und 3-Stufen-Schalter und steuert zwei Hoverboard-Platinen (Gen2.1.4, Firmware `hoverboard 2.1.4 single uartBus #0/#1`) über eine gemeinsame UART-Leitung (19200 Baud). Dazu eine Handy-Seite im eigenen WLAN "Bobbycar".

- Verdrahtung: [docs/3-verdrahtung.md](../../docs/3-verdrahtung.md) (auch im Kopf von `esp32-controller.ino`)
- Hochladen, WLAN, Handy-Seite: [docs/4-esp32-einrichten.md](../../docs/4-esp32-einrichten.md)
- Protokoll zu den Platinen: [docs/uartbus-protokoll.md](../../docs/uartbus-protokoll.md)
- Wheelie-Kontrolle (optional, Lagesensor MPU-6050): [docs/6-wheelie-kontrolle.md](../../docs/6-wheelie-kontrolle.md)

## Dateien

| Datei | Inhalt |
|---|---|
| `esp32-controller.ino` | Hauptprogramm: Eingänge, Gas-Logik, uartBus, Webserver, Einstellungen |
| `webpage.h` | Handy-Seite (HTML/CSS/JS als String) |
| `throttle.c`, `throttle.h` | **Kopie** aus `firmware/throttle/` – dort ändern, dann hierher kopieren |
| `wheelie.c`, `wheelie.h` | **Kopie** aus `firmware/wheelie/` (Wheelie-Kontrolle) – dort ändern, dann hierher kopieren |
| `swdflash.c`, `swdflash.h` | **Kopie** aus `firmware/swdflash/` (Platinen per SWD flashen) – dort ändern, dann hierher kopieren |
| `pc-test/` | Test am PC mit Attrappen für WiFi, WebServer, Preferences und Wire (simulierter MPU-6050) |

## Test am PC

```sh
sh tools/run-tests.sh      # aus dem Hauptordner des Repos
```
