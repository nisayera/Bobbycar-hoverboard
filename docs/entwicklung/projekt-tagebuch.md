# Projekt-Tagebuch: Bobbycar mit Hoverboard-Komponenten

> **Historisch.** Diese Seite zeigt, wie das Projekt entstanden ist (verworfene Ideen, Weg A/B). Für den Nachbau gilt die [Anleitung im Hauptordner](../../README.md#nachbau-anleitung). Der aktuelle Aufbau ist Weg A mit ESP32 als Gas-Controller.

Stand: 11.12.2026 (nach AutoDetect-Sitzung). Details zur Platine stehen in [`../referenz/pin-tabelle-iB-2018-REV1.0.md`](../referenz/pin-tabelle-iB-2018-REV1.0.md).

## Ziel
- Bobbycar (alternativ eine selbst geschweißte fahrende Bierkiste mit 4 Rädern) mit 2 Hoverboard-Nabenmotoren (6,5 Zoll, Vollgummi, ca. 350 W) als Antrieb.
- Bedienung: Drehgasgriff YFFS-3S-THROTTLE mit Vor-/Rückwärts-Schalter und 3 Leistungsstufen (50/75/100 %, rückwärts max. 50 %).
- Ein/Aus über den originalen Taster, Notabschaltung bei Signalverlust des Gasgriffs, sanfte Rampen.
- Mechanische Bremse wird zusätzlich gebraucht (keine Rekuperation geplant, wegen BMS der Einhell-Akkus).
- Akku: 2 x Einhell Power X-Change 18 V in Reihe = 36 V. Später evtl. eigener 10S-Akku mit dem alten Hoverboard-BMS.
- ~~Kein zusätzlicher Arduino/ESP32: Gas direkt an die Motorplatine.~~ Verworfen: alle ADC-Pins der Platine sind belegt, deshalb liest jetzt ein ESP32 den Gasgriff.

## Hardware, die da ist
- Hoverboard mit 2 Steuerplatinen **iB-2018-REV1.0** (Chip GD32F130C8T6, eine Platine pro Rad), 2 Motoren, defekter Originalakku (10S, Zellen tiefentladen).
- ST-Link V2 (Flashen), USB-TTL-Adapter CP2102 (serielle Verbindung), Labornetzteil (max. ca. 32 V), Multimeter, Oszilloskop, Widerstände (2 x 10 kOhm für den Gas-Spannungsteiler), Lackdraht 0,1-0,15 mm (zum Abgreifen von Chip-Pins).

## Zwei mögliche Wege

### Weg A: jetzige GD32F130-Platinen
- **11.12.: Platine ist RoboDurdens Layout Gen2.1.4, fertige Firmware läuft.** Mit Firmware "single uartBus #0" lässt sich der Motor über die Bridge-Weboberfläche (Gas-Emulation, Totmann-Knopf) vor und zurück fahren.
- **11.12.: Beide Platinen gemeinsam gefahren** (Stand nach Neu-Flashen: **#0 = Platine mit 4-poligem LED-Kabel und Summer, #1 = Platine mit 3-poligem LED-Kabel ohne Summer**). Busverdrahtung zum Test: Adapter-GND an GND beider Platinen, Adapter-TXD an RX beider Platinen, Adapter-RXD nur an TX einer Platine (TX-Ausgänge nicht zusammenschalten). Das alte Master-Slave-Verbindungskabel wird nicht mehr gebraucht. Achtung: die Platinen beim Verkabeln eindeutig markieren (#0/#1), sie wurden einmal vertauscht.
- Geplanter Aufbau: beide Platinen mit uartBus-Firmware (#0 und #1) an einer gemeinsamen Datenleitung, ein kleiner Mikrocontroller (umgesetzt mit einem ESP32, `firmware/esp32-controller`) liest Gasgriff und Schalter und sendet die Sollwerte; Gas-Logik aus `firmware/throttle` läuft dort.
- Bekannt: Motorendstufe (6 Pins), Hall-Pins PA0-PA2 (per AutoDetect bestätigt), Batteriespannung PA5, Selbsthaltung PA3, Taster PA4 (Pull-up), LED-Board PA15/PB3/PB4, Flashen per OpenOCD, serielle Verbindung (Pinfinder PB6/PB7).
- Fehlt: Strommessung (Kandidat PA6, wichtig als Schutz), Hall-Reihenfolge, 4 freie Pins für Gas und Schalter (müssen per Lackdraht direkt am Chip abgegriffen werden).
- Werkzeug: Pinfinder/AutoDetect von RoboDurden über die serielle Verbindung, gesteuert mit der Bridge (`tools/bridge`).
- Firmware-Basis: RoboDurden "Hoverboard-Firmware-Hack-Gen2.x-GD32".

### Weg B: andere Platine kaufen (Single-Mainboard)
- Eine Hauptplatine für beide Motoren mit **STM32F103RCT6** (bevorzugt) oder GD32F103RCT6.
- Dafür gibt es die dokumentierte FOC-Firmware von EmanuelFeru (hoverboard-firmware-hack-FOC) und Bobbycar-Varianten (z. B. Protomosh "hoverboard-firmware-hack-FOC-bbcar"). Pinbelegung dokumentiert, Gas über die Seitenplatinen-Stecker (PA2/PA3 als ADC).
- Schalter für Vor/Rück und 3 Stufen brauchen vermutlich eigenen Zusatzcode (Logik liegt in `firmware/throttle`).
- Kandidat: Kleinanzeigen-Angebot (neu, ca. 25 € VB), Fotos zeigen STM32F103RCT6, Platine "G2 20160617". Noch nicht gekauft, offen: Seitenplatinen-Stecker, Spannung.
- Vor dem Kauf: Foto vom Chip, beide Motoranschlüsse sichtbar, Stecker fotografieren lassen. Nach dem Kauf: Pinbelegung an wenigen Stellen mit dem Multimeter prüfen, Chip evtl. entsperren.

### Empfehlung (Stand 11.12., nachts)
Weg A ist jetzt deutlich einfacher als gedacht: Firmware-Basis Gen2.1.4 vorhanden und getestet. Offen ist vor allem, wie der Gasgriff angeschlossen wird (alle ADC-Pins belegt).

### Frühere Empfehlung
Hold, Button und Led sind erledigt (11.12.). Hall-Pins am 11.12. bestätigt. Offen an Weg A: Hall-Reihenfolge (HallOrder scheiterte, später per Firmware ausprobieren) und Strommessung (Kandidat PA6). Weg B ist weniger Messarbeit.

## Sicherheit beim Arbeiten
- Not-Aus ist immer das Netzteil.
- Netzteil ca. 30 V, Strombegrenzung ca. 2 A, nicht unter 20 V.
- Motor fest montieren oder dicke Phasenkabel abziehen, wenn nicht gebraucht.
- Pinfinder-Stufe 0 ("do all") und VBatt steuern den Motor an.

## Arbeiten mit Claude über die Bridge
1. `screen` beenden, Netzteil aus.
2. `python3 tools/bridge/bridge.py` starten (Details: [`tools/README.md`](../../tools/README.md)), Browser zeigt `http://localhost:8765`.
3. Claude liest `session.log`/`status.json`, sendet Tasten über `inbox/*.cmd` und schreibt Anweisungen nach `claude_message.txt` (rechts in der Weboberfläche, mit "Erledigt"-Knopf).
4. Beobachtungen (LED, Motor, Strom) in das Feld "Beobachtung für Claude" schreiben.
5. Häkchen "Claude darf Tasten senden" sperrt Claude jederzeit.

## Wheelie-Kontrolle (12.12.)
- Ziel: Beim kräftigen Anfahren soll die Front nicht abheben (Antrieb hinten, viel Drehmoment).
- Neigung über MPU-6050 (GY-521) an GPIO32/33, weil GPIO21/22 für SWD reserviert sind.
- Komplementärfilter statt nur Beschleunigungssensor: Anfahren mit 0,3 g sähe sonst wie 17° Front-hoch aus. Zusätzlich wird die Beschleunigung aus der Raddrehzahl abgezogen.
- Verworfen: Wheelie aktiv halten (Balancieren) – auf einem Bobbycar zu gefährlich. Nur begrenzen.
- Sensor weg bei eingeschalteter Kontrolle → sanft auf 40 % statt weiter mit voller Leistung.
- Am PC getestet (Logik, Sketch mit Sensor-Attrappe, Simulator). Am echten Fahrzeug noch offen.

## Wheelie halten (12.12.)
- Wunsch: Wheelie nicht nur verhindern, sondern halten (wie bei manchen E-Motorrädern).
- Umsetzung: Modus "Halten", PID-Regler auf Zielwinkel (bis 60°). Das Gas bleibt Obergrenze, loslassen = Front runter. Überschlag-Schutz ab Ziel + 8°.
- Gelernt am Pendel-Modell: Integral nur nahe am Ziel, sonst lädt es sich beim Hochziehen auf und die Front schießt drüber. Nahe am Kipppunkt hilft ohne Bremse nichts mehr.
- Bremsen ist optional (Standard 0), weil Rückspeisung das Akku-BMS abschalten kann.
- Beim Verhindern pendelte sich mit Dauer-Vollgas ein kleiner Dauer-Wheelie ein → Begrenzung sinkt jetzt weiter, solange die Front über der Schwelle ist.
- Startwerte P/I/D aus dem Modell, am Fahrzeug einstellen.

## Erste Inbetriebnahme mit ESP32 (12.12.)
- ESP32-Firmware per esptool-js im Browser aufgespielt (ohne Arduino IDE), Gasgriff, Schalter und beide Platinen mit Motor laufen.
- TX/RX zwischen ESP32 und Platine mussten getauscht werden.
- Beide Platinen antworten, Motor dreht mit dem Gasgriff, Schalter (Rückwärts, Stufen) funktionieren.
- Diagramme (Gesamtverdrahtung, ESP32-Pinbelegung, SWD) als SVG in `docs/bilder/`.

## Platinen über den ESP32 flashen (12.12.)
- Ziel: RoboDurden-Updates ohne ST-Link und ohne Aufschrauben, über die Handy-Seite.
- ESP32 spricht SWD per Bitbanging (GPIO18/19 für #0, 21/22 für #1), hält den GD32 an, löscht nur die nötigen 1-KB-Seiten, schreibt Halbwörter, prüft alles zurück, startet neu.
- Nicht blockierend: eine Seite pro Durchlauf, Webserver bleibt erreichbar, Motoren bekommen 0.
- Getestet gegen einen bitgenau simulierten GD32 (`firmware/swdflash/swd_sim.c`), auch WAIT-Antworten, Ausleseschutz, Schreibschutz, verfälschte Bytes.

## Gehäuse, Taster und Verkabelung (13./14.12.)
- Drei Gehäuse zum Drucken (Bambu Lab A1 Mini): Motorplatine (zweimal) und ESP32 + Regler, als CadQuery-Skripte in `cad/`, Doku in `7-gehaeuse.md`. Rechnerisch gegen die Maße geprüft, noch nicht am echten Teil: Prüfschablone ausdrucken, bevor das ganze Gehäuse gedruckt wird.
- ESP32-Gehäuse: U-förmiger Kabelschlitz nach oben offen (Deckel schließt von oben), dazu eine **Masse-Schraube** und eine **5-Volt-Schraube** (M3 direkt in den Kunststoff, Ringösen übereinander, 36 mm Abstand).
- Fahrfreigabe: zuerst Taster an GPIO33 (inzwischen durch einen Knopf auf der Handy-Seite ersetzt, siehe unten). Nach dem Start, nach Fehler, Kalibrieren und Flashen sind die Motoren gesperrt. Scharf nur bei losgelassenem Gas. Piezo (von der Motorplatine abgelötet) an GPIO32 für die Töne. Das ist kein Not-Aus.
- Pins: Der Lagesensor liegt jetzt an GPIO13 (SDA) / GPIO14 (SCL), weil GPIO32/33 für Piezo und Taster gebraucht werden und GPIO18/19, 21/22 dem SWD-Flashen gehören.
- Stecker (JST-XH-Art, bewusst unterschiedliche Polzahl gegen Verwechseln): Gasgriff 6, Platine #0 4, Platine #1 3, Akku zum Regler 2.
- Offen: Regler-Modul für 36-42 V ist mit LM2596 und 35-V-Kondensatoren zu knapp (am Labornetzteil bis 32 V ok, am Fahrzeug Modul mit mindestens 60 V verwenden). Platine mit 3-Pin-Kabel muss als #1 geflasht sein. Lochabstand der Motorplatine mit der Prüfschablone gegenprüfen.

## Töne und Flash-Webseite (14.12.)
- Summer (GPIO32) kann jetzt Melodien: Startmelodie, Flashen läuft, Flashen fertig (Fanfare), Flashen fehlgeschlagen (tief abwärts). Ein aktiver Summer behält seine feste Tonhöhe, dann zählen Länge und Pausen.
- Flash-Webseite `docs/flash/` (ESP Web Tools): Firmware in vier Teilen (Bootloader, Partitionen, boot_app0, Programm), damit die gespeicherten Einstellungen erhalten bleiben. Dazu die Platinen-Dateien `uartBus #0/#1` (RoboDurden 2.1.4, unverändert, GPL-3.0).

## Alle Werte frei einstellbar (14.12.)
- Wunsch: keine Vorgabe-Grenzen, auch Unsinn soll einstellbar sein. Die Handy-Seite hat unter jedem Regler ein Zahlenfeld ohne Grenzen, die Firmware klemmt nur noch den Typbereich (uint16) und schützt vor Absturz (Totzone unter 1000 wegen Division durch null, Gasweg mit Spanne).
- Stufen über 1000 gehen unverändert an die Platinen (Ausgabe höchstens 32767, sonst würde das Vorzeichen kippen). Was die Platine mit Werten über 1000 macht, bestimmt ihre Firmware.
- Unverändert bleiben die Sicherungen, die keine Einstellung sind: Taster-Freigabe, Gas-Fehler, 500-ms-Abschaltung der Platinen, Überschlag-Schutz.

## Fahrfreigabe ohne Taster (14.12.)
- Der Taster an GPIO33 ist nicht verbaut und aus der Firmware entfernt. Die Fahrfreigabe läuft in Software: Knopf "Scharf schalten" / "Sperren" auf der Startseite der Handy-Seite (`/api/arm`).
- Gleiche Regeln wie vorher: nach Start, Fehler, Kalibrieren und Flashen gesperrt; scharf nur bei losgelassenem Gas und ohne Fehler; Sperren geht immer. Doppelton = scharf, ein langer Ton = gesperrt, dreimal kurz = abgelehnt.
- GPIO33 ist wieder frei.

## Erste Inbetriebnahme am Fahrzeug (14.-17.12.)
- Alles verkabelt und die Firmware aus dem Repo aufgespielt. Der ESP32 leuchtet rot, wenn die Akkus drin sind; WLAN, Handy-Seite, Gaswert, Vor/Rück und die drei Stufen werden live richtig angezeigt. Die Spannung der Platine #0 folgt dem Netzteil bzw. dem Akku (also antwortet #0 und die Befehle kommen an).
- **Problem:** Auch scharf geschaltet drehen sich die Räder nicht. Der Summer (aus der Platine ausgelötet und an GPIO32) hat beim ersten Test nicht gepiept. Früher (12.12.) liefen die Motoren.
- Verdacht: Die Motorkabel (3 Phasen + Hall) wurden um 30 cm verlängert und zum Kabelstamm verklebt (Ader vertauscht, Kurzschluss Phase/Hall, schlechte Lötstelle). Weitere Kandidaten: Akku-BMS schaltet bei Last ab, Platine in Fehlerzustand. Prüfreihenfolge steht in `docs/5-inbetriebnahme.md` (Fehlersuche). Noch nicht geklärt.
- Zum Summer: Passiver Piezo geht mit dem Rechtecksignal, ein aktiver Summer mit eigener Tonhöhe braucht Gleichspannung (siehe 14.12. "Töne"). Ein Selbsttest beim Einschalten lag auf dem Zweig `gehaeuse-taster`, wurde nicht übernommen, weil `main` inzwischen die Töne über den Summer und die Fahrfreigabe in der Software hat.

## Lenkeradapter (16./17.12.)
- Das Original-Lenkrad kommt ab; die Lenkstange (Ø10, 40 mm sichtbar, Querloch Ø5 bei 22 mm, ca. 15° nach hinten geneigt) bleibt. Dafür ein 3D-gedruckter Adapter mit Vierschrauben-Klemmung für den Lenker (Mittelstück Ø29). Doku in `8-lenkeradapter.md`, Konstruktion in `cad/lenkeradapter.py`.
- Ablauf der Änderungen: Lenkermitte erst +40/+40 mm, dann +50/+50, jetzt **+60 mm vor und +80 mm hoch** über der Stangenspitze; weiche, runde Formen statt Ecken (erst Loft mit Wulst, dann ein durchgehendes gebogenes Rohr mit Abrundung zum Block); Hülsenunterkante gerade senkrecht zur Stange (eine waagerechte, schräg zur Stange liegende Kante würde beim Lenken schleifen) und 5 mm weiter nach unten; Klemmblock um die 15° der Stange gedreht (Schrauben zeigen nach vorne-oben).
- Lehre: Loft-Formen und Rundungen scheitern in CadQuery oft an der Boolean-Vereinigung. Hilft: Tangentenlängen des Rohrs leicht ändern (hier 34/26 mm); STL auf Wasserdichtigkeit prüfen.

## Ursache gefunden: J1-Brücke (23.12.)
- Warum die Räder nicht drehten: J1 war dauerhaft gebrückt. Die Firmware wartete auf das Loslassen des Tasters, antwortete dabei über UART, gab den Motor aber nie frei.
- Lösung: 6 Bytes im fertigen Binary geändert (`tools/patch-j1.py`), über den ESP32 geflasht. Der erste Versuch brach mit "SWD-Fehler (FAULT)" ab, der zweite klappte. Beide Motoren drehen wieder.
- Offen: Rückspeisung vor dem Akkubetrieb absichern (Bremschopper, ca. 44 V), DC-DC-Wandler für mindestens 60 V, Watchdog beim SWD-Flashen anhalten.

## Nächste Schritte
1. Hall-Reihenfolge und Strommessung klären (eigene Testfirmware oder weitere AutoDetect-Versuche, Weg A).
2. Entscheidung Weg A oder B, ggf. Platine kaufen.
3. Firmware aufsetzen, Gas-Logik integrieren (`adc_idle_nom` = 518, erledigt), Schalter einbinden.
4. Erster Test mit festgelegtem Motor am Netzteil, dann Fahrzeug.
5. Mechanik: Rahmen, Lenkung, mechanische Bremse.
6. Gehäuse drucken und prüfen (Prüfschablone zuerst), Stecker crimpen, Regler für 36-42 V tauschen.
7. ~~Räder drehen nicht~~ gelöst am 23.12. (J1-Brücke).
8. Lenkeradapter: Passprobe drucken, Neigung der Stange nachmessen, dann Körper und Frontplatte.
