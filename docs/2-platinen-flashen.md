# 2. Platinen flashen

Ziel: Beide Platinen bekommen RoboDurdens fertige Firmware **"hoverboard 2.1.4 single uartBus"**, die eine als Teilnehmer **#0**, die andere als **#1**. Danach hören beide auf dieselbe serielle Leitung (19200 Baud) und reagieren nur auf ihre eigene Nummer.

## 2.1 Platine erkennen

- Aufdruck **iB-2018-REV1.0** und **36V**, Chip **GD32F130C8T6** (U6), Gate-Treiber FD6287T (U1).
- Mit dem Foto `Overview/Gen2.1.4.jpg` aus [RoboDurden/Hoverboard-Firmware-Hack-Gen2.x](https://github.com/RoboDurden/Hoverboard-Firmware-Hack-Gen2.x) vergleichen.
- Passt es nicht: nicht einfach flashen, sondern erst die Pins mit dem Pinfinder bestimmen (siehe [Pin-Tabelle](referenz/pin-tabelle-iB-2018-REV1.0.md)).

**Platinen jetzt markieren** (Klebeband, Edding): **#0** und **#1**. Hier: #0 = Platine mit 4-poligem LED-Kabel und Summerplatz, #1 = Platine mit 3-poligem LED-Kabel. Die Platinen wurden beim Testen schon einmal vertauscht.

## 2.2 Software besorgen

1. **Firmware:** Aus dem Repo [RoboDurden/Hoverboard-Firmware-Hack-Gen2.x](https://github.com/RoboDurden/Hoverboard-Firmware-Hack-Gen2.x), Ordner `BinariesReadyToFlash/`:
   - `hoverboard 2.1.4 single uartBus #0.bin`
   - `hoverboard 2.1.4 single uartBus #1.bin`
   - optional zum ersten Funktionstest: `hoverboard 2.1.4 master Dummy.bin` (Motor dreht langsam vor und zurück)
2. **OpenOCD:** [xPack OpenOCD](https://github.com/xpack-dev-tools/openocd-xpack/releases) (getestet: 0.12.0-7), entpacken z. B. nach `~/openocd/`.
3. Optional **STM32CubeProgrammer** zum Entsperren (siehe 2.4).

> **Falle:** STM32CubeProgrammer (2.24.0) kann den GD32 lesen und löschen, aber **nicht beschreiben** ("failed to download Sector[0]"). Zum Schreiben OpenOCD nehmen.

## 2.3 ST-Link anschließen

| ST-Link V2 | Platine |
|---|---|
| SWDIO | U6 **Pin 34** (PA13) |
| SWCLK | U6 **Pin 37** (PA14) |
| GND | GND der Platine |
| 3,3 V | **nicht** anschließen |

Pin-Zählung am Chip: Text aufrecht, Pin 1 unten links, gegen den Uhrzeigersinn. Obere Reihe von links: Pin 36, 35, **34**, … – linke Seite von oben: **37**, 38, … (Details: [Pin-Tabelle Abschnitt 2](referenz/pin-tabelle-iB-2018-REV1.0.md#2-orientierung-auf-der-platine-u6)). Am einfachsten dünnen Lackdraht vorsichtig an die Beinchen löten.

**Stromversorgung beim Flashen:** Labornetzteil ca. 30 V, Strombegrenzung ca. 2 A, nicht unter 20 V. Damit die Platine ohne gedrückten Taster an bleibt, den Ein/Aus-Taster (J1) mit einem Jumper überbrücken (nach dem Flashen mit Original-Firmware wieder entfernen, siehe 2.8). Motor-Phasenkabel abziehen oder den Motor festhalten (beim Start zuckt er kurz).

## 2.4 Entsperren (nur falls nötig)

Ab Werk ist der Chip oft auslesegeschützt. Mit STM32CubeProgrammer per ST-Link verbinden (der Chip wird als STM32F10x medium-density, ID 0x410, erkannt), Read-Out-Protection auf Level 0 setzen bzw. Full Chip Erase ausführen. Danach muss der Chip als RDP 0 ohne Schreibschutz erscheinen. Die Originalfirmware ist dann gelöscht.

## 2.5 Flashen mit OpenOCD

Platine #0:

```sh
~/openocd/xpack-openocd-0.12.0-7/bin/openocd -c "set CPUTAPID 0x2ba01477" \
  -f interface/stlink.cfg -f target/stm32f1x.cfg \
  -c "program \"<Pfad>/hoverboard 2.1.4 single uartBus #0.bin\" verify exit 0x08000000"
```

Erwartet wird **"Verified OK"**. Danach Netzteil aus und wieder an. Für Platine #1 dasselbe mit `… uartBus #1.bin`.

`set CPUTAPID 0x2ba01477` ist nötig, weil der GD32 eine andere ID meldet als ein echter STM32.

## 2.6 Kurztest (optional, ohne ESP32)

Mit einem USB-TTL-Adapter und der [Bridge](../tools/README.md#bridge) lässt sich jede Platine einzeln fahren: Adapter **gekreuzt** an den 4-poligen Stecker "GND TX RX 5V" (Adapter-RXD → Platinen-TX, Adapter-TXD → Platinen-RX, GND → GND, 5 V frei lassen), Bridge starten, "Fahrmodus" einschalten, Gas-Knopf gedrückt halten.

Erwartet (Rad frei, 31 V): Gas ±300 dreht vor/zurück, 0,1-0,2 A; Gas ±1000 ca. 0,3-1,0 A. Die Platine meldet Spannung, Strom und Drehzahl zurück.

## 2.7 Später: Updates über den ESP32 (ohne ST-Link)

Sind die Platinen einmal entsperrt und geflasht, kann der ESP32 neue Firmware selbst aufspielen – über die Handy-Seite, ohne ST-Link und ohne Mac. Der ESP32 spricht dafür das SWD-Protokoll selbst ([`firmware/swdflash/`](../firmware/swdflash/)).

**Einmal verdrahten.** Hat die Platine schon eine SWD-Leiste (3V3, CLK, DIO, GND), kommen CLK, DIO und GND dorthin. Sonst dünne Drähte direkt an den GD32 löten wie beim ST-Link. Möglichst kurz halten, unter ca. 30 cm:

![SWD-Verkabelung](bilder/swd-verkabelung.svg)

| Platine | SWD-Leiste | GD32 (U6) | ESP32 |
|---|---|---|---|
| #0 | DIO | Pin 34 (PA13, SWDIO) | **GPIO18** |
| #0 | CLK | Pin 37 (PA14, SWCLK) | **GPIO19** |
| #1 | DIO | Pin 34 (PA13, SWDIO) | **GPIO21** |
| #1 | CLK | Pin 37 (PA14, SWCLK) | **GPIO22** |

GND ist über die Platinen-Stecker schon gemeinsam (zusätzlich GND der SWD-Leiste an den ESP32). Kein 3,3 V verbinden. Optional je 100 Ω in Reihe in die Leitungen als Schutz. Solange nicht geflasht wird, sind die ESP32-Pins hochohmig und stören nicht.

**Flashen:**

1. Fahrzeug **aufbocken** (die Platine startet am Ende neu, der Motor kann kurz zucken), Gas los, Räder stehen.
2. Handy-Seite → **System** → **Platinen flashen**: Platine #0 oder #1 wählen, **Verbindung testen** (zeigt "verbunden: Chip 410, 64 KB Flash").
3. Passende Datei wählen, z. B. `hoverboard 2.1.4 single uartBus #0.bin` für #0. Steht im Dateinamen `#0`/`#1` und passt nicht zur gewählten Platine, lehnt die Seite ab.
4. Bestätigen, **Flashen**. Löschen, Schreiben und Prüfen dauern wenige Sekunden. Während dessen bekommen beide Motoren 0.
5. "FERTIG" → die Platine startet neu. Gas einmal loslassen, dann geht es weiter.

Der ESP32 löscht nur die Seiten, die die Datei braucht, liest alles zurück und vergleicht. Bei "FEHLER" einfach nochmal flashen – die Platine bleibt per SWD erreichbar. Bei "SWD-Fehler (FAULT)" bei 0 % vorher die Platine ca. 10 s stromlos machen (vermutete Ursache: Der Watchdog der Platine läuft weiter, während der ESP32 sie anhält; nicht bestätigt). Ist der Ausleseschutz aktiv (neue Platine), geht es nur mit ST-Link (2.4).

## 2.8 J1 dauerhaft gebrückt

Die Original-Firmware wartet beim Start, bis der Taster an J1 losgelassen wird. Ist J1 dauerhaft gebrückt, antwortet die Platine zwar, gibt aber den Motor nie frei. Dafür gibt es eine angepasste Variante auf der [Flash-Seite](https://nisayera.github.io/Bobbycar-hoverboard/flash/) (`uartBus-0-j1.bin` / `uartBus-1-j1.bin`), erzeugt mit [`tools/patch-j1.py`](../tools/patch-j1.py):

- wartet nicht auf das Loslassen des Tasters,
- ignoriert den Taster im Betrieb,
- schaltet sich nicht mehr nach 8 Minuten Inaktivität ab.

⚠️ Die Platinen sind damit an, sobald der Akku angeschlossen ist. Ein **Hauptschalter** ist Pflicht.

Weiter mit [3. Verdrahtung](3-verdrahtung.md).
