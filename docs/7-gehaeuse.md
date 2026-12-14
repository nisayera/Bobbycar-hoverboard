# 7. Gehäuse zum Drucken

Drei Gehäuse: je eines für die zwei Motorplatinen (gleich, zweimal drucken) und eines für ESP32 und Spannungsregler. Gedruckt auf einem Bambu Lab A1 Mini (Bauraum 180 × 180 × 180 mm). Alle Schrauben sind M3 Imbus und werden direkt in den Kunststoff gedreht, keine Gewindeeinsätze. Die Modelle werden mit CadQuery aus Python-Skripten erzeugt, die fertigen Dateien liegen in `cad/modelle/` (STL zum Drucken, STEP zum Weiterbearbeiten).

```sh
pip install cadquery
python3 cad/controller_gehaeuse.py cad/modelle
python3 cad/esp32_gehaeuse.py cad/modelle
```

## Motorplatine (`controller_gehaeuse.py`)

- Platine 130 × 54 mm, vier Befestigungslöcher 124 × 45 mm (Ø 3), Kondensatoren 15 mm nach oben, Kühlkörper 20 mm nach unten.
- Boden und Deckel, Außenmaß ca. 140 × 64 × 45 mm (+ 4 mm Deckel). Platine auf vier Stützen mit Rippen zur Wand, Schrauben M3 × 10; Deckel mit vier Schrauben M3 × 16.
- Fenster in der Vorderwand und Aussparungen in der Rückwand für die Stecker, Lüftungsschlitze in Boden und Deckel.
- `Controller-Pruefschablone` ist eine dünne Schablone zum Anhalten an die echte Platine, um die Lochabstände zu prüfen, bevor man das ganze Gehäuse druckt.

## ESP32 und Spannungsregler (`esp32_gehaeuse.py`)

- ESP32-DevKit 52 × 29 mm (vier Löcher 2 mm vom Rand), Regler 43,5 × 21 mm (zwei Löcher diagonal). Außenmaß ca. 105 × 71 × 26 mm (+ 4 mm Deckel).
- Ausschnitt für USB-C in der linken Wand. Daneben ein **U-förmiger Kabelschlitz** (14 mm tief, nach oben offen): die Kabel werden von oben eingelegt, der Deckel schließt ihn.
- **Masse-Schraube** und **5-Volt-Schraube**: zwei Schraubsockel rechts im Gehäuse, 36 mm auseinander, damit sich nichts berührt. Die Kabel bekommen kleine Ringösen, die übereinander mit einer M3-Schraube direkt in den Sockel geschraubt werden. Masse: M3 × 20 (bis ca. 10 Ringösen). 5 V: M3 × 15 (bis ca. 5 Ringösen).
- Deckel mit sechs Schrauben M3 × 16, Lüftungsschlitze über dem Regler.

## Stecker

Vier Steckverbinder (JST-XH-Art) mit unterschiedlicher Polzahl, damit nichts verwechselt werden kann:

| Stecker | Pole | Belegung |
|---|---|---|
| Gasgriff | 6 | rot (5 V), schwarz (GND), grün, blau, braun, weiß |
| Platine #0 | 4 | GND, TX, RX, (5 V frei) |
| Platine #1 | 3 | GND, RX, (TX frei) |
| Akku zum Regler | 2 | 36 V, GND (mit kleiner Sicherung) |

Am Gasgriff-Kabel werden schwarz, gelb und violett vorher zu einer Masseleitung zusammengeführt. Der Spannungsteiler (2 × 10 kΩ) sitzt auf der ESP-Seite des Steckers. Ein vollständiger Belegungsplan zum Anschauen: [referenz/esp32-belegung.html](referenz/esp32-belegung.html).

## Fahrfreigabe (Scharfschalter, optional)

Standard im Sketch: **ohne** Taster (`USE_ARM_BUTTON 0`). Die Motoren laufen, sobald das Gas einmal im Leerlauf war; GPIO33 bleibt frei. Wer den Taster einbauen will, setzt am Anfang von `esp32-controller.ino` `USE_ARM_BUTTON` auf 1. Dann gilt:

Ein Taster (der Scharfschalter) an GPIO33 gibt die Motoren frei: einmal drücken = scharf (Doppelton), nochmal = gesperrt (ein langer Ton). Nach jedem Start ist gesperrt. Scharf wird nur bei losgelassenem Gas und ohne Fehler. Gaskabel ab oder Fehler sperrt sofort. Der Ton kommt von einem Piezo an GPIO32 (zum Beispiel der von der Motorplatine abgelötete). Das ist **kein Not-Aus**: dafür bleibt ein Hauptschalter in der Akkuleitung.
