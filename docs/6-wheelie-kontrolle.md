# 6. Wheelie-Kontrolle (optional)

Hoverboard-Motoren haben beim Anfahren so viel Drehmoment, dass ein Bobbycar mit Antrieb hinten vorne abheben kann. Die Wheelie-Kontrolle misst mit einem Lagesensor die Neigung des Fahrzeugs und nimmt **vorwärts Leistung weg, sobald die Front hochkommt**. Danach gibt sie die Leistung langsam wieder frei, damit die Front nicht gleich wieder steigt.

Sie ist **ab Werk ausgeschaltet**. Ohne Sensor fährt alles wie bisher.

> ⚠️ Die Wheelie-Kontrolle ist eine Hilfe, keine Garantie. Sie ersetzt weder die mechanische Bremse noch vernünftige Stufen-/Rampen-Einstellungen. Erst aufgebockt testen, dann in Stufe 1 auf freier Fläche.

## Was sie macht

| Situation | Verhalten |
|---|---|
| Neigung unter **Greift ab** (Standard 4°) | keine Begrenzung |
| Neigung zwischen **Greift ab** und **Leistung 0 bei** (12°) | Vorwärts-Sollwert wird linear bis auf 0 begrenzt |
| Front steigt schnell | greift früher: Neigung + Drehrate × 0,15 s (Vorhersage) |
| Front wieder unten | Leistung kommt in **Wieder freigeben in** (0,8 s) zurück, kein Ruck |
| Neigung über 45° (umgekippt, hochkant) | **beide Richtungen 0**, bis das Fahrzeug wieder auf den Rädern steht |
| Sensor fehlt oder fällt aus (bei eingeschalteter Kontrolle) | Leistung sinkt in 1 s sanft auf **40 %**, Status "SENSOR WEG"; kommt der Sensor zurück, wird er automatisch wieder genutzt |
| Rückwärts | wird nur beim Umkippen begrenzt |

Begrenzt wird immer nur nach unten – die Kontrolle gibt nie mehr Leistung als der Gasgriff.

## Teile

| Teil | Hinweis |
|---|---|
| Lagesensor **MPU-6050** auf Modul **GY-521** | ca. 3 €, Beschleunigung + Drehrate. Nachbauten (MPU-6500/9250 auf ähnlichen Modulen) gehen meist auch. |
| 4 Kabel, kurz halten (unter ca. 30 cm) | I2C mag keine langen Leitungen neben Motorkabeln |

## Anschluss

| GY-521 | ESP32 |
|---|---|
| VCC | **3V3** |
| GND | GND |
| SDA | **GPIO32** |
| SCL | **GPIO33** |
| AD0, INT, XDA, XCL | frei lassen |

GPIO21/22 (die üblichen I2C-Pins) bleiben für das spätere Flashen per SWD reserviert, deshalb GPIO32/33. Ändern lässt sich das oben in `esp32-controller.ino` (`PIN_IMU_SDA`, `PIN_IMU_SCL`).

## Einbau

- **Flach** und **fest** am Rahmen verschrauben/kleben, Bauteilseite nach oben. Wackelt das Modul, misst es Unsinn.
- Möglichst weit weg von Motorkabeln und Platinen, nicht direkt auf dem Motor (Vibration).
- Eine der aufgedruckten Achsen (X oder Y) soll in Fahrtrichtung zeigen. Leicht schief ist kein Problem, das gleicht "Waagerecht speichern" aus.

## Einrichten auf der Handy-Seite

Unter **Einstellen → Wheelie-Kontrolle**:

1. Fahrzeug einschalten. Bei **Sensor** muss "ok" stehen, sonst Verdrahtung prüfen (im seriellen Monitor steht beim Start `Lagesensor MPU-6050: gefunden`).
2. **Sensor-Achse nach vorn** wählen (Aufdruck auf dem Modul, z. B. +X), "Änderungen speichern".
3. **Test:** Front von Hand anheben – die angezeigte Neigung muss **positiv** werden und ungefähr stimmen. Wird sie negativ oder bewegt sich kaum, andere Achse wählen.
4. Fahrzeug auf **ebenen Boden** stellen, nicht anfassen, **Waagerecht speichern**. Danach steht die Neigung bei ca. 0°.
5. **Wheelie-Kontrolle ein**, speichern (wird im Stillstand übernommen).
6. Aufgebockt testen: Gas geben, Front von Hand anheben – der Sollwert muss zurückgehen, auf der Fahren-Seite steht "Wheelie GREIFT".

Achse und Nullpunkt bleiben bei "Werkseinstellungen" erhalten, sie gehören zum Einbau.

## Einstellen

- **Greift ab:** kleiner = greift früher, aber auch bei Bodenwellen/Rampen. 3-5° passt bei ca. 50 cm Radstand (Front ca. 3-4 cm hoch).
- **Leistung 0 bei:** Abstand zu "Greift ab" bestimmt, wie hart sie eingreift. Großer Abstand = weicher.
- **Wieder freigeben in:** zu kurz → Front steigt gleich wieder ("Hoppeln"), zu lang → träge nach dem Aufsetzen.

Bergauf zählt die Steigung mit: Bei 10 % Steigung (ca. 6°) greift sie mit Standardwerten schon. Wer steile Rampen fährt, stellt "Greift ab" höher.

## Wie es funktioniert

Code: [`firmware/wheelie/`](../firmware/wheelie/) (hardwareunabhängig, mit Tests), im Sketch die Kopie `wheelie.c/.h`.

- Der Beschleunigungssensor liefert die Neigung aus der Schwerkraft, ist aber durch Anfahren und Vibration gestört. Der Drehratensensor (Kreisel) reagiert sofort, driftet aber. Ein **Komplementärfilter** (Zeitkonstante 2,5 s) nimmt kurzfristig den Kreisel und langfristig die Schwerkraft.
- Die Beschleunigung aus der Raddrehzahl von Platine #0 wird abgezogen, damit kräftiges Anfahren nicht wie "Front hoch" aussieht. Dafür muss die Tacho-Anzeige auf der Seite ungefähr km/h zeigen.
- Die Drift des Kreisels wird im Stillstand automatisch nachgelernt.
- Der Sensor wird alle 20 ms gelesen (I2C, 400 kHz, Timeout 5 ms – ein hängender Sensor hält die Regelschleife nicht auf).

## Fehlersuche

| Symptom | Ursache / Abhilfe |
|---|---|
| Sensor "nicht gefunden" | SDA/SCL vertauscht, VCC nicht an 3V3, Modul defekt. Adresse muss 0x68 sein (AD0 offen/GND). |
| Neigung wird beim Anheben negativ | falsche Achse: das Gegenstück wählen (+X ↔ −X) |
| Neigung ändert sich beim Anheben kaum | falsche Achse: X ↔ Y tauschen |
| greift beim normalen Anfahren | Modul wackelt, "Waagerecht speichern" vergessen, oder "Greift ab" zu klein |
| "SENSOR WEG" während der Fahrt, Leistung auf 40 % | Wackelkontakt, Kabel zu lang oder neben Motorkabeln. Notfalls Kontrolle ausschalten. |
| "UMGEKIPPT", obwohl es steht | "Waagerecht speichern" bei schräg gestelltem Fahrzeug gemacht → auf ebenem Boden wiederholen |

Am PC ausprobieren: Der [ESP32-Simulator](../tools/README.md#esp32-simulator) hat einen Regler "Neigung" und einen Knopf "Sensor ab".
