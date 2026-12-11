# Hoverboard-Controller iB-2018-REV1.0 (GD32F130C8T6, FD6287T): Messungen, Pins, Erkenntnisse

Stand: 9.12.2026. Ziel dieses Dokuments: Man soll in Jahren mit dieser Platine weiterarbeiten können, ohne Messungen zu wiederholen. Gemessene Fakten sind getrennt von Vermutungen. "OFFEN" = noch nicht bekannt.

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
Pin 13: 52,25 k, Pin 14: 9,77 k, Pin 15: 0,93 k, Pin 16: 10,97 k, Pin 17/18/19: je 3,2 k (Pin 17 gegen 19 = 6,3 k, also nicht verbunden). Pin 17-19 (PA7, PB0, PB1) wahrscheinlich unbelegt, Kandidaten für Gas-Eingang und Schalter.
CN1 DATA gegen GND: 15,5 k. DATA gegen Pin 14: 27 k (läuft vermutlich über GND, kein Nachweis einer Verbindung).

## 4. AutoDetect/Pinfinder-Ergebnisse (9.12.)
- **VBATT = PA5** (Handtest: PA5 folgt der Netzteilspannung, bei ca. 24 V zeigt es ca. 23,8 V, bei ca. 30 V ca. 29,5 V; mit der Standard-Skalierung des Programms also fast direkt die echte Spannung). Der Test: Spannung am Netzteil ändern und beobachten, ob der Wert mitgeht.
- **PA0 ist NICHT VBatt**: konstant 6,72 V (passt dazu, dass PA0 ein Hall-Eingang mit Pull-up ist, siehe Tabelle). Das Programm listete trotzdem "#define VBATT PA0", das ist falsch und muss von Hand korrigiert werden.
- PA4: konstant ca. 6,73 V, Funktion OFFEN (vermutlich Pull-up oder fester Pegel).
- Andere Stufen (Hold/Selbsthaltung, LED, Hall-Bestätigung, Button, Strommessung, Buzzer): OFFEN. Stufe VBatt wurde ohne Motorphasen-Kabel nicht automatisch fertig, weil die Automatik den Motor drehen will (siehe 5.).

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
Dateien: `firmware/throttle/` (throttle.h, throttle.c, test_throttle.c). Filter, Totzone 5 %, Rampe hoch 1,5 s / runter 0,8 s, Notabschaltung sofort bei Signalverlust (ADC < 310 oder > 3000), Start und Wiederanlauf nur mit Gas im Leerlauf, Richtungswechsel nur im Stillstand, Fahrstufe jederzeit wechselbar, Schalter entprellt. Geplante Änderung: `adc_idle_nom` von 496 auf 518 setzen (passt zum gemessenen Leerlauf 0,835 V halbiert), noch nicht eingetragen. Pins und Schalter-Dekodierung kommen aus der Firmware-Umgebung.

## 9. Erkenntnisse und Fallen
- J1 (Ein/Aus) hat keinen Durchgang zu R94, R63, R62, R56.
- LED-Platinen: Board 2 mit 5 LEDs (4 Drähte), Board 1 mit 4 LEDs (3 Drähte).
- Beim Start der Pinfinder-Firmware zuckt der Motor kurz (Motor deshalb festlegen oder Phasenkabel abziehen).
- Reihenfolge nicht verwechseln: erst "hit ENTER" mit einem Enter, dann Menü.

## 10. Entscheidung/Stand 9.12.
Die Pin-Suche an diesen GD32F130-Platinen ist aufwendig (Selbsthaltung, Taster, Strommessung, LED, 4 Pins für den Gasgriff noch OFFEN). Alternative, die geprüft wird: eine **einzelne Hoverboard-Hauptplatine mit beiden Motorcontrollern** (Chip STM32F103RCT6 oder GD32F103RCT6). Dafür gibt es die FOC-Firmware von EmanuelFeru und eine Bobbycar-Variante (Protomosh "hoverboard-firmware-hack-FOC-bbcar", nur für Single-Mainboards mit diesen Chips). Beim Kauf: Foto vom Chip verlangen, zwei Motoranschlüsse mit je 3 dicken Kabeln und zwei 4-polige Seitenplatinen-Stecker erwarten.

## 11. Noch offen
Selbsthaltung, Taster-Pin, Strommessung (R34/R35, U2), LED, Buzzer, Hall-Zuordnung, 4 freie Pins für den Gasgriff, Mechanik (Rahmen, Lenkung, mechanische Bremse), Akku/BMS/Rekuperation.
