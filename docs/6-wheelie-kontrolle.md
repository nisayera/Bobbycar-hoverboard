# 6. Wheelie-Kontrolle (optional)

Hoverboard-Motoren haben beim Anfahren so viel Drehmoment, dass ein Bobbycar mit Antrieb hinten vorne abheben kann. Die Wheelie-Kontrolle misst mit einem Lagesensor die Neigung des Fahrzeugs. Sie hat zwei Modi:

- **Verhindern:** Sobald die Front hochkommt, wird vorwärts Leistung weggenommen, bis sie wieder unten ist.
- **Halten:** Du ziehst die Front mit Gas hoch, der ESP32 hält sie auf einem einstellbaren **Zielwinkel** (5-60°). Dein Gas bleibt dabei die Obergrenze: loslassen = Front kommt runter.

Sie ist **ab Werk ausgeschaltet**. Ohne Sensor fährt alles wie bisher.

> ⚠️ Die Wheelie-Kontrolle ist eine Hilfe, keine Garantie. Sie ersetzt weder die mechanische Bremse noch vernünftige Stufen-/Rampen-Einstellungen. Erst aufgebockt testen, dann in Stufe 1 auf freier Fläche.

## Modus Verhindern

| Situation | Verhalten |
|---|---|
| Neigung unter **Greift ab** (Standard 4°) | keine Begrenzung |
| Neigung zwischen **Greift ab** und **Leistung 0 bei** (12°) | Vorwärts-Sollwert wird linear bis auf 0 begrenzt |
| Front steigt schnell | greift früher: Neigung + Drehrate × 0,15 s (Vorhersage) |
| Front wieder unten | Leistung kommt in **Wieder freigeben in** (0,8 s) zurück, kein Ruck |
| Neigung über 45° (umgekippt, hochkant) | **beide Richtungen 0**, bis das Fahrzeug wieder auf den Rädern steht |
| Sensor fehlt oder fällt aus (bei eingeschalteter Kontrolle) | Leistung sinkt in 1 s sanft auf **40 %**, Status "SENSOR WEG"; kommt der Sensor zurück, wird er automatisch wieder genutzt |
| Rückwärts | wird nur beim Umkippen begrenzt |

Begrenzt wird immer nur nach unten – die Kontrolle gibt nie mehr Leistung als der Gasgriff. Bleibt das Gas voll offen, setzt die Front immer wieder auf, statt in einem kleinen Dauer-Wheelie hängen zu bleiben.

## Modus Halten

> ⚠️ **Hier kann man sich richtig wehtun.** Ein Fahrzeug, das auf dem Hinterrad fährt, kann nach hinten überschlagen. Helm, freie Fläche, langsam herantasten: erst kleiner Zielwinkel (5-10°) und Stufe 1, erst aufgebockt, dann mit jemandem, der hinten sichert. Die Startwerte für die Regler stammen aus einem Rechenmodell, nicht von einem echten Fahrzeug – sie müssen am Fahrzeug eingestellt werden.

| Situation | Verhalten |
|---|---|
| Neigung unter **Regler übernimmt ab** (4°) | volle Leistung nach Gas – damit ziehst du die Front hoch |
| darüber, Gas offen | der ESP32 regelt die Leistung so, dass die Front auf dem **Zielwinkel** bleibt (PID-Regler) |
| Gas weniger als der Regler will | dein Gas gilt – der Regler gibt **nie mehr** als der Gasgriff |
| Gas los | Leistung 0, die Front kommt runter |
| Front über Ziel + 8° | Überschlag-Schutz: Leistung wird bis Ziel + 15° auf 0 genommen |
| Front über Ziel + 25° (höchstens 85°) | gilt als umgekippt: Motoren 0 |
| Sensor weg | wie beim Verhindern: sanft auf 40 % – die Front kommt runter |

**Der Kipppunkt** ist der Winkel, bei dem der Schwerpunkt (Fahrer + Fahrzeug) genau über der Hinterachse liegt. Darüber fällt das Fahrzeug von selbst nach hinten – **ohne Bremse kann der ESP32 das nicht mehr retten**, Leistung wegnehmen reicht dann nicht. Der Zielwinkel muss also deutlich darunter liegen. Bei einem Bobbycar mit Fahrer liegt der Kipppunkt grob bei 30-50°, am besten vorsichtig ausprobieren (Fahrzeug von Hand hochkippen, Neigung auf der Seite ablesen, wo es von selbst nach hinten will).

### Einstellen

| Einstellung | Start | Wirkung |
|---|---|---|
| Zielwinkel | 15° | bis 60° einstellbar, muss unter dem Kipppunkt liegen |
| Kraft (P) | 60 | Promille Leistung pro Grad Abweichung. Zu hoch: Front zittert. Zu niedrig: hängt unter dem Ziel durch |
| Nachführen (I) | 60 | gleicht bleibende Abweichung aus (Fahrergewicht, Steigung). Zu hoch: langsames Schaukeln |
| Dämpfung (D) | 12 | bremst schnelles Hochkommen. Zu niedrig: schießt beim Hochziehen übers Ziel. Zu hoch: zittert |
| Bremsen beim Überziehen | 0 % | erlaubt dem Regler, kurz zu bremsen, wenn die Front zu hoch ist. Rettet Situationen nahe am Kipppunkt, **aber**: Bremsen speist in den Akku zurück, manche Akkus (BMS) schalten dabei ab – mitten im Wheelie wäre das schlimm. Nur mit Akku, der Rückspeisung verträgt |

Vorgehen: Zielwinkel klein, langsam Gas – hängt die Front unter dem Ziel durch, P erhöhen; schießt sie beim Hochziehen drüber, D erhöhen; zittert sie, P oder D senken.

Am PC ausprobieren: Im [Simulator](../tools/README.md#esp32-simulator) "Physik an" drücken, dann kommt die Neigung aus einem einfachen Modell (Kipppunkt 40°) und reagiert auf die Leistung.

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
| SDA | **GPIO13** |
| SCL | **GPIO14** |
| AD0, INT, XDA, XCL | frei lassen |

GPIO21/22 bleiben für das spätere Flashen per SWD reserviert, GPIO32 ist für den Piezo belegt, deshalb liegt der Sensor an GPIO13/14. Ändern lässt sich das oben in `esp32-controller.ino` (`PIN_IMU_SDA`, `PIN_IMU_SCL`).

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
- Modus Halten: PID-Regler auf den Zielwinkel, Integralanteil nur nahe am Ziel (±5°), damit er sich beim Hochziehen nicht auflädt. Getestet mit einem Pendel-Modell (Kipppunkt 40°): 15, 25 und 35° werden auf ±2° gehalten, 38° ohne Bremse nicht (überschlägt sich → Motoren 0), mit 30 % Bremse schon.
- Der Sensor wird alle 20 ms gelesen (I2C, 400 kHz, Timeout 5 ms – ein hängender Sensor hält die Regelschleife nicht auf).

## Fehlersuche

| Symptom | Ursache / Abhilfe |
|---|---|
| Sensor "nicht gefunden" | SDA/SCL vertauscht, VCC nicht an 3V3, Modul defekt. Adresse muss 0x68 sein (AD0 offen/GND). |
| Neigung wird beim Anheben negativ | falsche Achse: das Gegenstück wählen (+X ↔ −X) |
| Neigung ändert sich beim Anheben kaum | falsche Achse: X ↔ Y tauschen |
| greift beim normalen Anfahren | Modul wackelt, "Waagerecht speichern" vergessen, oder "Greift ab" zu klein |
| "SENSOR WEG" während der Fahrt, Leistung auf 40 % | Wackelkontakt, Kabel zu lang oder neben Motorkabeln. Notfalls Kontrolle ausschalten. |
| Halten: Front hängt unter dem Ziel | Gas nicht weit genug offen (Gas ist die Obergrenze) oder P/I zu klein |
| Halten: Front schießt übers Ziel, Überschlag-Schutz greift | D erhöhen, langsamer Gas geben, Zielwinkel kleiner |
| Halten: Front zittert/brummt | P oder D zu hoch, Sensor nicht fest genug montiert |
| "UMGEKIPPT", obwohl es steht | "Waagerecht speichern" bei schräg gestelltem Fahrzeug gemacht → auf ebenem Boden wiederholen |

Am PC ausprobieren: Der [ESP32-Simulator](../tools/README.md#esp32-simulator) hat einen Regler "Neigung", einen Knopf "Sensor ab" und "Physik an" für den Modus Halten.
