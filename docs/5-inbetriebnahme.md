# 5. Inbetriebnahme

Reihenfolge einhalten. Jeder Schritt erst, wenn der vorige klappt.

## 5.1 Am Labornetzteil, Räder frei

1. Fahrzeug aufbocken oder Motoren festklemmen, sodass sich die Räder frei drehen können.
2. Labornetzteil auf ca. **30 V, Strombegrenzung ca. 2 A**. Die Hand bleibt am Netzteil (Not-Aus).
3. ESP32 zunächst per USB vom PC versorgen (serieller Monitor offen), GND mit den Platinen verbunden.
4. Platinen einschalten (Taster oder Jumper an J1).
5. Im seriellen Monitor muss bei `#0` die Spannung erscheinen (ca. 30 V). Steht dort `(keine Antwort)`: TX/RX vertauscht oder GND fehlt.

## 5.2 Gasgriff kalibrieren

Auf der Handy-Seite unter **Kalibrieren**:

1. "Kalibrieren starten" – ab jetzt bekommen die Motoren immer 0.
2. Gas ganz loslassen → "Leerlauf übernehmen" (erwartet ca. 500-530).
3. Gas ganz aufdrehen und halten → "Vollgas übernehmen" (erwartet ca. 2600).
4. Gas loslassen, "Kalibrieren beenden".

Werte außerhalb des plausiblen Bereichs lehnt der ESP32 ab (Meldung auf der Seite).

## 5.3 Erste Bewegung

1. Stufe 1, vorwärts. Gas loslassen, 0,5 s warten (Status wechselt auf **BEREIT**).
2. Langsam Gas geben: beide Räder müssen **vorwärts** drehen.
3. Dreht ein Rad falsch herum: auf der Seite "Motor #0 umkehren" bzw. "#1 umkehren" umschalten, speichern (wird im Stillstand übernommen). Standard: #1 ist umgekehrt, weil der Motor gespiegelt eingebaut ist.
4. Rückwärts-Schalter testen (nur im Stillstand wirksam), alle 3 Stufen testen.
5. Gaskabel im Betrieb abziehen: Status muss sofort auf **FEHLER** gehen und die Räder stoppen. Erst nach 0,5 s Gas im Leerlauf geht es weiter.

Strom bei freien Rädern: ca. 0,1-1 A. Deutlich mehr deutet auf falsche Hall-/Phasenzuordnung hin → sofort Netzteil aus.

## 5.4 Im Fahrzeug

- Erst wenn Mechanik und **mechanische Bremse** fertig sind.
- Versorgung ESP32 über DC-DC-Wandler (36 V → 5 V), Sicherung und Hauptschalter in die Akku-Plus-Leitung.
- Erste Fahrten in Stufe 1 auf freier Fläche.
- Hebt die Front beim Anfahren ab: Rampe "Anfahren" verlängern oder die [Wheelie-Kontrolle](6-wheelie-kontrolle.md) einbauen.

## Bremsverhalten: Freilauf statt Rückspeisung

Beim Loslassen des Gases und im gesperrten Zustand sendet der ESP32 Sollwert 0 **mit gesetztem Disable-Bit**. Die Platinen schalten damit ab (Freilauf), statt die Motoren mit Sollwert 0 oder einer Rampe nach unten aktiv zu bremsen. Aktives Bremsen kann Energie in den Akku zurückspeisen, und das mögen die Einhell-Akkus nicht. Es gibt dadurch **keine elektrische Bremse**: das Fahrzeug rollt aus und steht an einer Steigung nicht von selbst.

- Umschalten: `COAST_ON_RELEASE` oben in `esp32-controller.ino` (1 = Freilauf, 0 = altes Verhalten mit Bremsrampe).
- Nicht erfasst: Teilweises Zurücknehmen des Gases senkt den Sollwert und kann noch bremsen. Die Wheelie-Kontrolle bremst im Modus Verhindern und Halten bewusst aktiv, wenn sie eingreift. Bergab über der Leerlaufdrehzahl kann der Akku immer noch laden.
- Nicht geprüft am Fahrzeug: ob die Platinenfirmware beim Disable-Bit sofort abschaltet oder erst nach etwa einer Sekunde ausläuft. Prüfung: Räder in der Luft, Gas geben, loslassen und auf der Handy-Seite die Spannung `#0`/`#1` beobachten. Steigt sie beim Loslassen über den Ruhewert, speist das Fahrzeug zurück.

## Fehlersuche

| Symptom | Ursache / Abhilfe |
|---|---|
| Status bleibt auf "GAS LOSLASSEN" | Gas ist nicht im Leerlauf oder Leerlauf falsch kalibriert → neu kalibrieren |
| Status "FEHLER" | Gas-Signal außerhalb des gültigen Bereichs: Kabel, Spannungsteiler und 5-V-Versorgung des Griffs prüfen |
| `(keine Antwort)` im seriellen Monitor | TX/RX vertauscht, GND fehlt, Platine #0 aus oder falsche Firmware (#0/#1 verwechselt) |
| Nur ein Rad dreht | Platine hat dieselbe Nummer wie die andere geflasht bekommen, oder ihr RX hängt nicht an GPIO17 |
| Motor brummt/ruckelt, hoher Strom | Hall-Stecker oder Phasen falsch, Platine passt nicht zum Layout Gen2.1.4 |
| Platine startet neu | Netzteil-Strombegrenzung zu knapp oder Spannung unter 20 V |
| Einstellungen wirken nicht | Werden nur im Stillstand übernommen – Gas los, Räder stehen lassen |
| Leistung plötzlich nur noch ca. 40 % | Wheelie-Kontrolle ein, aber Lagesensor weg (Status "SENSOR WEG") → [Schritt 6](6-wheelie-kontrolle.md#fehlersuche) |

Mehr Messwerte und bekannte Fallen: [Pin-Tabelle](referenz/pin-tabelle-iB-2018-REV1.0.md).
