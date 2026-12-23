# 1. Stückliste

## Antrieb

| Teil | Anzahl | Hinweis |
|---|---|---|
| Hoverboard (gebraucht/defekt reicht) mit **2 Split-Platinen iB-2018-REV1.0** | 1 | Chip GD32F130C8T6, Aufdruck "36V", eine Platine pro Rad. Andere Platinen siehe unten. |
| Hoverboard-Nabenmotoren 6,5", ca. 350 W, mit Hallsensoren | 2 | kommen aus dem Hoverboard |
| Original-LED-Platinen + Ein/Aus-Taster | – | optional, die Platinen laufen auch ohne |

**Andere Platine?** Diese Anleitung gilt genau für das Layout **Gen2.1.4** (Foto: `Overview/Gen2.1.4.jpg` in [RoboDurden/Hoverboard-Firmware-Hack-Gen2.x](https://github.com/RoboDurden/Hoverboard-Firmware-Hack-Gen2.x)). Andere Split-Platinen brauchen ein anderes Binary aus demselben Repo, die Pins findet RoboDurdens Pinfinder/AutoDetect (Vorgehen in [referenz/pin-tabelle](referenz/pin-tabelle-iB-2018-REV1.0.md#4-autodetectpinfinder-ergebnisse-stand-1112)). Eine einzelne Hauptplatine für beide Motoren (STM32F103RCT6) nimmt man besser mit der FOC-Firmware von EmanuelFeru.

## Steuerung

| Teil | Anzahl | Hinweis |
|---|---|---|
| ESP32 DevKit (ESP32-WROOM, "ESP32 Dev Module") | 1 | GPIO34 muss herausgeführt sein |
| Drehgasgriff **YFFS-3S-THROTTLE** (Hall, 5 V) mit Vor/Rück- und 3-Stufen-Schalter | 1 | andere Hall-Gasgriffe gehen auch, dann neu kalibrieren |
| Widerstand 10 kΩ | 2 | Spannungsteiler für das Gas-Signal (5 V → 3,3 V) |
| DC-DC-Wandler 36 V → 5 V (Eingang für mind. 60 V; Module mit 35-V-Kondensatoren reichen nicht) | 1 | Versorgung des ESP32 im Fahrzeug |
| Lagesensor **MPU-6050** (Modul GY-521) | 1 | optional, für die [Wheelie-Kontrolle](6-wheelie-kontrolle.md) |
| Kabel, Stecker (z. B. JST-XH/Dupont), Schrumpfschlauch | – | |

## Akku

| Teil | Hinweis |
|---|---|
| 2 × Einhell Power X-Change 18 V in Reihe (= 36 V) + 2 Akku-Adapter | Plan dieses Projekts. Alternativ ein 10S-Hoverboard-Akku (36 V). |
| Sicherung (z. B. 15-20 A) und Hauptschalter in der Plus-Leitung | dringend empfohlen |

⚠️ Beim Abbremsen speisen die Motoren zurück (gemessen: kurz 31,8 V bei 31 V Versorgung). Ein Akku-BMS, das Ladestrom über die Entladeanschlüsse nicht verträgt, kann dabei abschalten. Rekuperation ist nicht geplant; zum Schutz vor Überspannung ist ein Bremschopper vorgesehen, noch nicht gebaut ([5.5](5-inbetriebnahme.md#55-rückspeisung-beim-bremsen-offen)).

## Werkzeug

| Teil | Wofür |
|---|---|
| ST-Link V2 (Clone reicht) | Platinen flashen (SWD) |
| USB-TTL-Adapter 3,3 V (z. B. CP2102) | Testen der Platinen ohne ESP32 (Bridge/Simulator), optional |
| Labornetzteil, mind. 32 V, Strombegrenzung | erste Tests (ca. 30 V, 2 A) |
| Multimeter | Spannungen/Durchgang prüfen |
| Lötkolben, dünner Draht (z. B. Lackdraht 0,1-0,15 mm) | SWD-Anschluss am Chip |
| PC/Mac mit Arduino IDE, xPack OpenOCD, Python 3 | Software |

## Mechanik (noch offen)

Bobbycar oder eigener Rahmen, Motorhalter für die Achsen der Nabenmotoren, Lenkung, **mechanische Bremse**, Gehäuse für Platinen und Akku.
