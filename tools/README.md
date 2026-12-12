# Werkzeuge

Beide Python-Programme brauchen nur die Python-Standardbibliothek (ab 3.8). Getestet unter macOS; unter Linux den Port mit `--port /dev/ttyUSB0` angeben. Windows wird nicht unterstützt (es fehlt `termios`).

## Bridge

`tools/bridge/bridge.py` – USB-TTL-Adapter (z. B. CP2102) im Browser. Zum Testen einzelner Platinen ohne ESP32 und für den Pinfinder.

```sh
python3 tools/bridge/bridge.py            # Adapter wird gesucht (/dev/cu.usbserial-* usw.)
python3 tools/bridge/bridge.py --port /dev/ttyUSB0 --baud 19200
```

Öffnet `http://localhost:8765`:

- **Konsole:** Text von der Platine, Tasten senden (`{ENTER}`, `{ESC}`, `{WAIT 500}`).
- **Fahrmodus** (nur mit Firmware "uartBus"): Gas-Regler, Gas wirkt nur, solange der Knopf "Gas (gedrückt halten)" gehalten wird. Rückmeldung mit Spannung, Strom, Drehzahl.
- **Datei-Schnittstelle für Claude/Skripte:** Protokoll in `session.log`, Status in `status.json`, Befehle als Dateien in `inbox/*.cmd` (oder `sh tools/bridge/send.sh '2{ENTER}'`), Anweisungen an den Menschen in `claude_message.txt`. Das Häkchen "Claude darf Tasten senden" sperrt das jederzeit. Diese Dateien sind in `.gitignore` und gehören nicht ins Repo.

Vorher ein laufendes `screen` auf dem Port beenden. Not-Aus ist immer das Netzteil.

## ESP32-Simulator

`tools/esp32-sim/esp32_sim.py` – dieselbe Handy-Seite wie auf dem ESP32 (`webpage.h`) mit derselben Gas-Logik und Wheelie-Kontrolle (`throttle.c` und `wheelie.c` werden beim Start mit `cc` übersetzt). Gasgriff, Schalter, Neigung und "Sensor ab" stellt man über ein Simulator-Feld oben auf der Seite ein. Mit "Physik an" kommt die Neigung aus einem einfachen Fahrzeug-Modell (Kipppunkt 40°) und reagiert auf die Leistung – damit lässt sich der Wheelie-Modus "Halten" ausprobieren.

```sh
python3 tools/esp32-sim/esp32_sim.py               # reine Simulation, http://localhost:8766
python3 tools/esp32-sim/esp32_sim.py --port auto   # steuert echte Platinen über den USB-Adapter
python3 tools/esp32-sim/esp32_sim.py --lan         # auch vom Handy im selben WLAN erreichbar
```

Mit `--port` vorher die Bridge beenden (Port belegt). Totmann: Kommt 0,5 s lang kein Signal von der Seite, gilt das Gas als abgezogen.

Braucht einen C-Compiler (macOS: Xcode Command Line Tools).

## Prüfskripte

| Skript | Zweck |
|---|---|
| `run-tests.sh` | Alle PC-Tests (Gas-Logik, Wheelie-Kontrolle, ESP32-Sketch mit Attrappen) und Prüfung, ob die Kopien im ESP32-Ordner aktuell sind |
| `check-privacy.sh` | Sucht vor dem Commit nach Passwörtern, Tokens und persönlichen Pfaden |
