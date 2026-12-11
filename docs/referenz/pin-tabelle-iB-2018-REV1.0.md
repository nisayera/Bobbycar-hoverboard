# Hoverboard-Controller iB-2018-REV1.0 (GD32F130C8T6, FD6287T): Messungen, Pins, Erkenntnisse

> Referenz mit allen Messungen. Für den Nachbau reicht die [Anleitung](../../README.md#nachbau-anleitung). Abschnitte 3-11 sind in der Reihenfolge der Untersuchung entstanden; ältere Annahmen sind durch den Befund direkt hierunter überholt. Der Gasgriff hängt inzwischen am ESP32, nicht an der Platine.

> **Wichtigster Befund (11.12.2026): Diese Platine ist RoboDurdens Layout "Gen2.1.4" (früher "2.3").**
> Referenzfoto `Overview/Gen2.1.4.jpg` im Repo RoboDurden/Hoverboard-Firmware-Hack-Gen2.x zeigt genau diese Platine. Pinbelegung: `HoverBoardGigaDevice/Inc/defines/defines_2-1-4.h` im Repo RoboDurden/Hoverboard-Firmware-Hack-Gen2.x-GD32.
> Test mit der fertigen Firmware `BinariesReadyToFlash/hoverboard 2.1.4 master Dummy.bin` (per OpenOCD geflasht): **Motor dreht langsam vor und zurück, Hall-Reihenfolge stimmt.**
> Danach `hoverboard 2.1.4 single uartBus #0.bin` geflasht und per Bridge-Fahrmodus (19200 Baud über den 4-poligen Stecker PB6/PB7) gesteuert: **Gas ±300 vor/zurück funktioniert**, Antwort der Platine ohne CRC-Fehler: 31,0 V, 0,1-0,2 A (Rad frei), Drehzahlwert ca. ±1,37 bei Gas 300. Volles Gas ±1000 ebenfalls getestet: Drehzahlwert ca. ±4,5, Strom 0,3-1,0 A (Rad frei, 31 V). Beim Abbremsen stieg die gemessene Spannung kurz auf 31,8 V (Motor speist zurück) - beim späteren Akku (BMS) beachten.

### Offizielle Belegung Gen2.1.4 (passt zu allen eigenen Messungen)
| Funktion | Pin | eigene Messung |
|---|---|---|
| HALL_A / HALL_B / HALL_C | PA0 / PA1 / PA2 | bestätigt (Durchgang, AutoDetect, Dummy-Test) |
| PHASE_A / PHASE_B / PHASE_C (Phasenstrom-Messung) | PA7 / PB0 / PB1 | reagierten in der Hold-Stufe; **nicht frei** |
| LED_RED / LED_ORANGE / LED_GREEN | PB4 / PA15 / PB3 | LED-Board-Pins PA15/PB3/PB4 bestätigt (Farben laut RoboDurden evtl. vertauscht) |
| UPPER_LED / LOWER_LED | PC13 / PB5 | nicht gefunden (evtl. nicht bestückt) |
| BUZZER | PA11 | kein Summer bestückt |
| VBATT | PA5 (ADC_BATTERY_VOLT 0.025392524927) | bestätigt |
| CURRENT_DC | PA6 (MOTOR_AMP_CONV_DC_AMP 0.0201465201465) | Kandidat bestätigt |
| SELF_HOLD | PA3 | bestätigt |
| BUTTON_PU | PA4 | bestätigt |
| BLDC GH/GL, BH/BL, YH/YL | PA10/PB15, PA9/PB14, PA8/PB13 | bestätigt (Durchgang) |
| USART0 TX/RX | PB6 / PB7 (4-poliger Stecker "GND TX RX 5V") | bestätigt (Pinfinder-Verbindung) |

**Folge für den Gasgriff:** Alle ADC-fähigen Pins des GD32F130 (PA0-PA7, PB0, PB1) sind belegt. `REMOTE_ADC` der Firmware nutzt PA2/PA3, PA2 ist hier aber HALL_C. Der Gas-Eingang muss anders gelöst werden: gelöst mit einem ESP32 (`firmware/esp32-controller`).

Stand: 11.12.2026. Ziel dieses Dokuments: Man soll in Jahren mit dieser Platine weiterarbeiten können, ohne Messungen zu wiederholen. Gemessene Fakten sind getrennt von Vermutungen. "OFFEN" = noch nicht bekannt.

## 1. Platine im Überblick
- Typ: Split-Board (Gen2.x-Familie), eine Platine pro Rad, Aufdruck "iB-2018-REV1.0" und "36V". Zwei Platinen: Master und Slave möglich.
- MCU: GD32F130C8T6 (U6), 64 KB Flash. Gate-Treiber: FD6287T (U1). Strommessung um R34/R35, U2.
- Akku-Spannung: 36 V (Plan: 2x Einhell 18 V in Reihe). Akku-Spannungsteiler hängt an **PA5** (siehe 4.).
- Firmware-Familie dafür: RoboDurden "Hoverboard-Firmware-Hack-Gen2.x" (Code liegt im Repo Hoverboard-Firmware-Hack-Gen2.x-GD32), Pinfinder/AutoDetect als Vorstufe.

## 2. Orientierung auf der Platine (U6)
Foto fix, Text aufrecht. U6 = GD32, Pin 1 unten links, gegen den Uhrzeigersinn. Untere Reihe von links: Pin 1-12 (rechtestes Bein = Pin 12, 2. von rechts = 11, 3. von rechts = 10). Rechte Seite von unten nach oben: Pin 13-24 (oberstes Bein = Pin 24 = 3,3 V). Obere Reihe von links: 1.=Pin 36, 2.=35, 3.=34 (SWD DIO), 4.=33, 5.=32, 6.=31, 7.=30, 8.=29, 9.=28, 10.=27, 11.=26, 12.=25. Linke Seite von oben nach unten: Pin 37-48 (CLK = Pin 37; 3. von unten = Pin 46).

## 3. Gemessen (Durchgang)
| Signal | Quelle | Widerstand | U6 Pin | MCU-Pin |
|---|---|---|---|---|
| HIN1 | U1 Pin 1 | R109 | 31 | PA10 |
| HIN2 | U1 Pin 2 | R110 | 30 | PA9 |
| HIN3 | U1 Pin 3 | R111 | 29 | PA8 |
| LIN1 | U1 Pin 4 | R112 | 28 | PB15 |
| LIN2 | U1 Pin 5 | R107 | 27 | PB14 |
| LIN3 | U1 Pin 6 | R108 | 26 | PB13 |
| Hall (rechte Spalte) | CN2 | R73 (linkes Ende; R78 = Pull-up an 3,3 V) | 12 | PA2 |
| Hall (mittlere Spalte) | CN2 | R74 (linkes Ende) | 11 | PA1 |
| Hall (linke Spalte) | CN2 | R75 (linkes Ende) | 10 | PA0 |
| unbekannt (R56 unteres Ende, 10 kOhm, vermutlich Pull-down) | - | R56 | 46 | PB9 |

- Hall-Zuordnung zu den CN2-Kabeln (A/B/C) OFFEN, wird per Test (Permutation) gelöst. CN2-Kabel: schwarz, gelb, grün, blau, rot.
- Widerstände R73-R78 liegen waagerecht: links/rechts, nicht oben/unten.
- Pin-Funktionen sind aus dem Standard-Pinout, vor dem Flashen gegen das Datasheet prüfen.

### Widerstand gegen GND (Netzteil aus, Ω-Modus), rechte Seite U6
Pin 13: 52,25 k, Pin 14: 9,77 k, Pin 15: 0,93 k, Pin 16: 10,97 k, Pin 17/18/19: je 3,2 k (Pin 17 gegen 19 = 6,3 k, also nicht verbunden). Pin 17-19 (PA7, PB0, PB1) wahrscheinlich unbelegt, Kandidaten für Gas-Eingang und Schalter (Hold-Stufe hat nicht PA7 ergeben, sondern PA3; PA7/PB0 reagierten nur in der fehlerhaften ersten Hold-Runde).
CN1 DATA gegen GND: 15,5 k. DATA gegen Pin 14: 27 k (läuft vermutlich über GND, kein Nachweis einer Verbindung).

## 4. AutoDetect/Pinfinder-Ergebnisse (Stand 11.12.)
Ergebnisliste des Pinfinders nach Korrektur (Stufe 8 "Results"):

| Funktion | Pin | Wie ermittelt | Sicherheit |
|---|---|---|---|
| VBATT (Akkuspannung) | **PA5** | Handtest 9.12. (Wert folgt der Netzteilspannung: 24 V -> 23,8 V, 30 V -> 29,5 V), am 11.12. per 'f' im Pinfinder eingetragen | sicher |
| SELF_HOLD (Selbsthaltung) | **PA3** | Abschaltrunde der Hold-Stufe: Platine ging bei PA3 aus, Pinfinder hat PA3 gespeichert. Gegenprobe: in der Button-Stufe hielt PA3 die Platine ohne Jumper an | sehr wahrscheinlich |
| BUTTON_PU (Ein/Aus-Taster, mit Pull-up) | **PA4** | Button-Stufe: einziger Pin, der sich zwischen Taster offen/gebrückt ändert | wahrscheinlich |
| LED-Board (4 Drähte = 3 Signale + gemeinsam) | **PA15, PB3, PB4** | LED-Stufe: PA15 rot ("2. LED von 6"), PB3 rot, PB4 orange; Pinfinder speichert LED_RED=PB3, LED_ORANGE=PB4 | sicher (Zuordnung Farbe/Funktion egal) |
| LED auf der Platine, Summer | keine | nichts gefunden, kein Summer verbaut | - |
| CURRENT_DC (Strommessung) | OFFEN, Kandidat **PA6** | PA6 zeigt in der VBatt-Stufe konstant ca. 47,25 "V" (fester Pegel, vermutlich Ausgang des Strommess-Verstärkers mit Offset). Andere Gen2.x-Boards haben CURRENT_DC ebenfalls auf PA6 | Vermutung |
| HALL_A/B/C | **PA0, PA1, PA2** (Reihenfolge OFFEN) | Durchgangsmessung + Pinfinder-Stufe 5 "Hall" (11.12., Motor dreht dabei selbst, ca. 1,3 A bei 30 V) | Pins sicher, Reihenfolge offen |

**Fallen, die passiert sind:**
- Die Hold-Stufe misst die Akkuspannung über den gespeicherten VBATT-Pin. Solange dort noch das falsche PA0 stand, war ihr erstes Ergebnis ("SELF_HOLD PA7 //647", auch PB0 549) **falsch**. Erst VBATT korrekt setzen, dann Hold.
- In der Abschaltrunde ("nothing found ... board will shut off") gibt der Pinfinder Pin für Pin frei und speichert jeweils den aktuellen Pin; die Platine geht beim echten Haltepin aus, der bleibt gespeichert. Ergebnis erst nach Neustart mit '8' prüfen.
- PA0 hat konstant ca. 6,72 V (Hall-Eingang mit Pull-up), PA4 konstant ca. 6,77 V (Taster-Eingang mit Pull-up). Beide nicht VBATT.
- Der Pinfinder verarbeitet Tasten erst mit Enter (z. B. "4" + Enter). In der LED-Stufe nur den einen Buchstaben + Enter senden, keine Wörter.
- Bereits vergebene Pins überspringt die LED-Stufe im zweiten Durchlauf.
- Stufe 6 "HallOrder" scheiterte 5x mit "no unambiguous Hall order found": sie hat nur 3 s Zeit, der Motor dreht dabei leicht brummend in eine Richtung (ca. 1,3 A, nicht an der 2-A-Grenze). Reihenfolge deshalb später in der eigenen Firmware durch Ausprobieren der 6 Möglichkeiten bestimmen. Die Stufe CurrentDC wird erst nach erfolgreicher HallOrder freigeschaltet.

## 5. Bedienung/Verbindung
### Serielle Verbindung (CP2102 USB-TTL, 19200 Baud)
- Stecker "GND TX RX 5V" (4-polig, CN1). Adapter **gekreuzt**: Adapter-RXD an Platinen-TX, Adapter-TXD an Platinen-RX. 5 V/3,3 V des Adapters bleiben unverbunden. Auf dem Mac erscheint der Adapter als /dev/cu.usbserial-0001, Terminal: `screen /dev/cu.usbserial-0001 19200`. Beenden: Strg+A, dann K, dann Y. Alternativ die Bridge in `tools/bridge` (Weboberfläche).
- Spannungen am Stecker: TX/RX im Ruhezustand ca. 1,2 bis 1,5 V, bei gedrücktem Taster ca. 2,5 bis 2,6 V. Die 5-V-Leitung hat nur 5 V, solange der Taster gedrückt ist.
- Funktioniert mit der Pinfinder-Variante **tx=PB6 / rx=PB7**. Die Variante tx=PA2 / rx=PA3 liefert keine Ausgabe. Frühere Durchgangsmessung fand keine direkte Verbindung des Steckers zum Chip, die Verbindung läuft offenbar trotzdem (vermutlich über Widerstand oder Pegelanpassung), also die Messung nicht als Gegenbeweis nehmen.
- Menü (Pinfinder): 0 do all, 1 VBatt, 2 Hold, 4 Led, 5 Hall, 8 Results; 'f' battery voltage, 'x' delete pin, 'l' list, 'c' reset, 's' next stage, 'q' menu. Während einer laufenden Messung reagiert das Programm praktisch nur auf Enter (nächster Pin), andere Tasten nur im Menü bzw. verzögert ('l' zeigte seine Ausgabe erst später).
- Startablauf: "hit ENTER" mit genau einem Enter bestätigen, "hello :-)" abwarten, mehrere Warnzeilen, dann kommt das Menü.

### Stromversorgung beim Testen
- Die Firmware warnt "ONLY 2A constant current power supply or the hoverboard charger": Netzteil mit ca. 2 A Strombegrenzung nutzen. Labornetzteil schafft max. ca. 32 V (reicht). Nicht unter ca. 20 V gehen (bei 10 V startet die Platine neu).
- Die USB-Versorgung des Adapters reicht nicht, die Platine braucht die Hauptspannung.
- Selbsthaltung ist beim Test mit Jumper am Power-Taster (J1) überbrückt (Platine bleibt an, solange das Netzteil an ist).
- Bei angeschlossenem Motor brummt der Motor in der VBatt-Stufe und zieht ca. 100 W (3 A bei 32 V), die Platine startet teils neu. Laut Entwickler gewollt: die Batteriespannungs-Erkennung dreht den Motor und sucht den Pin, dessen Wert dabei abfällt. Ohne die dicken Motorkabel (Phasen, offene Enden isolieren) bleibt die Platine ruhig. Hall-Stecker kann angesteckt bleiben.

## 6. Flashen (wichtig)
- ST-Link V2 an SWD (DIO = U6 Pin 34, CLK = Pin 37, GND). Kein 3,3 V vom ST-Link anschließen, Platine mit Netzteil versorgen.
- **STM32CubeProgrammer 2.24.0 kann lesen und löschen, aber nicht schreiben** ("failed to download Sector[0]"), unabhängig von Netzteil, Geschwindigkeit, Reset- und Verbindungsmodus, auch nach Vollerase. Chip wird als STM32F10x medium-density (ID 0x410, 64 KB) erkannt. RDP nicht gesetzt, kein Schreibschutz.
- **OpenOCD funktioniert**: xPack OpenOCD 0.12.0-7 (auf dem Mac unter ~/openocd/xpack-openocd-0.12.0-7). Befehl:
  `~/openocd/xpack-openocd-0.12.0-7/bin/openocd -c "set CPUTAPID 0x2ba01477" -f interface/stlink.cfg -f target/stm32f1x.cfg -c "program \"<Pfad zur Datei>.bin\" verify exit 0x08000000"`
  Erwartet: "Verified OK". Nach "exit" ist die Platine neu zu starten (Netzteil aus/an).
- Pinfinder-Binaries aus dem RoboDurden-Repo (Ordner BinariesToTest): "hoverboard autodetect GD32F130 tx=PA2, rx=PA3.bin" und "... tx=PB6 rx=PB7.bin" (je 25424 Byte). Die PB6/PB7-Version war zuletzt geflasht (Board 2).
- Zustand: MCU entsperrt (RDP 0), sonst nichts Eigenes geflasht.

## 7. Gasgriff (Amazon, Drehgriff YFFS-3S-THROTTLE)
- Drei Stecker: Gas (+5 V rot, GND schwarz, Signal grün), 3 Stufen, Vor/Rück.
- **Gemessen**: Gas-Signal 0,835 V im Leerlauf, 4,2 V bei Vollgas (bei 5 V Versorgung).
- Spannungsteiler 2 x 10 kOhm auf 0,42 bis 2,1 V am Pin = ADC (12 Bit, 3,3 V) ca. 518 bis 2606. Kein Kondensator, Glättung in Software.
- **Rückwärts-Schalter**: Blau und Gelb verbunden = Rückwärts.
- **3 Stufen**: Violett ist gemeinsames GND. Braun-Violett verbunden = Stufe 1 (schwächste), offen = Stufe 2, Weiß-Violett verbunden = Stufe 3.
- Fahrstufen 50/75/100 %, Rückwärts auf 50 % begrenzt (anpassbar). Benötigt 3 freie Schalter-Pins plus 1 ADC-Pin am Controller (4 freie Pins OFFEN, Kandidaten PA7, PB0, PB1 und evtl. weitere).

## 8. Firmware-Logik (am PC getestet, 23 Tests)
Dateien: `firmware/throttle/` (throttle.h, throttle.c, test_throttle.c). Filter, Totzone 5 %, Rampe hoch 1,5 s / runter 0,8 s, Notabschaltung sofort bei Signalverlust (ADC < 310 oder > 3000), Start und Wiederanlauf nur mit Gas im Leerlauf, Richtungswechsel nur im Stillstand, Fahrstufe jederzeit wechselbar, Schalter entprellt. `adc_idle_nom` = 518 (gemessener Leerlauf 0,835 V halbiert), eingetragen. Pins und Schalter-Dekodierung kommen aus der Firmware-Umgebung.

## 9. Erkenntnisse und Fallen
- J1 (Ein/Aus) hat keinen Durchgang zu R94, R63, R62, R56.
- LED-Platinen: Board 2 mit 5 LEDs (4 Drähte), Board 1 mit 4 LEDs (3 Drähte).
- Beim Start der Pinfinder-Firmware zuckt der Motor kurz (Motor deshalb festlegen oder Phasenkabel abziehen).
- Reihenfolge nicht verwechseln: erst "hit ENTER" mit einem Enter, dann Menü.

## 10. Entscheidung/Stand 9.12.
Die Pin-Suche an diesen GD32F130-Platinen ist aufwendig (Selbsthaltung, Taster, Strommessung, LED, 4 Pins für den Gasgriff noch OFFEN). Alternative, die geprüft wird: eine **einzelne Hoverboard-Hauptplatine mit beiden Motorcontrollern** (Chip STM32F103RCT6 oder GD32F103RCT6). Dafür gibt es die FOC-Firmware von EmanuelFeru und eine Bobbycar-Variante (Protomosh "hoverboard-firmware-hack-FOC-bbcar", nur für Single-Mainboards mit diesen Chips). Beim Kauf: Foto vom Chip verlangen, zwei Motoranschlüsse mit je 3 dicken Kabeln und zwei 4-polige Seitenplatinen-Stecker erwarten.

## 11. Noch offen
Strommessung (Kandidat PA6, Stufe CurrentDC braucht laufenden Motor), Hall-Reihenfolge (Stufe 5, braucht Motor), 4 freie Pins für den Gasgriff, Mechanik (Rahmen, Lenkung, mechanische Bremse), Akku/BMS/Rekuperation.
