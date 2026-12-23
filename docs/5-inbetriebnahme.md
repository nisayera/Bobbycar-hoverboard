# 5. Inbetriebnahme

Reihenfolge einhalten. Jeder Schritt erst, wenn der vorige klappt.

## 5.1 Am Labornetzteil, Räder frei

1. Fahrzeug aufbocken oder Motoren festklemmen, sodass sich die Räder frei drehen können.
2. Labornetzteil auf ca. **30 V, Strombegrenzung ca. 2 A**. Die Hand bleibt am Netzteil (Not-Aus).
3. ESP32 zunächst per USB vom PC versorgen (serieller Monitor offen), GND mit den Platinen verbunden.
4. Platinen mit dem Taster an J1 einschalten und **loslassen**. Die Original-Firmware gibt den Motor erst frei, wenn der Taster losgelassen ist. Mit dauerhaft gebrücktem J1 läuft deshalb nur die [J1-Variante der Firmware](2-platinen-flashen.md#28-j1-dauerhaft-gebrückt).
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
- **Vor dem ersten Akkubetrieb:** Die Akkus haben voll bis ca. 42 V. Der DC-DC-Wandler muss das mit Reserve aushalten (Modul für mindestens 60 V), und die [Rückspeisung](#55-rückspeisung-beim-bremsen-offen) ist noch zu klären.
- Versorgung ESP32 über DC-DC-Wandler (36 V → 5 V), Sicherung und Hauptschalter in die Akku-Plus-Leitung.
- Erste Fahrten in Stufe 1 auf freier Fläche.
- Hebt die Front beim Anfahren ab: Rampe "Anfahren" verlängern oder die [Wheelie-Kontrolle](6-wheelie-kontrolle.md) einbauen.

## 5.5 Rückspeisung beim Bremsen (offen)

Beim Herunterregeln und beim schnellen Bergabrollen speisen die Motoren Strom zurück (gemessen: kurz 31,8 V bei 31 V Versorgung). Nimmt der Akku ihn nicht an, etwa weil er voll ist oder sein Schutz trennt, kann die Spannung hochschnellen. Wie sich die Einhell-Akkus dabei verhalten, ist nicht bekannt.

- **Geplant, noch nicht gebaut:** Bremschopper-Modul mit einstellbarer Schwelle (ca. 44 V, also über den vollen Akkus) und Bremswiderstand (Auslegung: ca. 5 Ω, 100 W auf einem Blech; vorher prüfen, ob das Modul 5 Ω erlaubt). Anschluss auf der Platinenseite hinter Sicherung und Hauptschalter.
- **Bis dahin entschärfen:** auf der Handy-Seite "Ausrollen" verlängern (z. B. 5000 ms). Das Fahrzeug schiebt dann länger nach, die mechanische Bremse ist Pflicht.
- Ein Test mit freien Rädern unterschätzt die Rückspeisung deutlich, weil der Schwung des beladenen Fahrzeugs fehlt.

## Fehlersuche

| Symptom | Ursache / Abhilfe |
|---|---|
| Status bleibt auf "GAS LOSLASSEN" | Gas ist nicht im Leerlauf oder Leerlauf falsch kalibriert → neu kalibrieren |
| Status "FEHLER" | Gas-Signal außerhalb des gültigen Bereichs: Kabel, Spannungsteiler und 5-V-Versorgung des Griffs prüfen |
| `(keine Antwort)` im seriellen Monitor | TX/RX vertauscht, GND fehlt, Platine #0 aus oder falsche Firmware (#0/#1 verwechselt) |
| Nur ein Rad dreht | Platine hat dieselbe Nummer wie die andere geflasht bekommen, oder ihr RX hängt nicht an GPIO17 |
| Platine antwortet (Spannung sichtbar), scharf und Gas wird gesendet, Motor bleibt völlig still, Stromaufnahme ändert sich nicht | J1 dauerhaft gebrückt mit Original-Firmware → [J1-Variante](2-platinen-flashen.md#28-j1-dauerhaft-gebrückt) flashen oder Brücke entfernen |
| Motor brummt/ruckelt, hoher Strom | Hall-Stecker oder Phasen falsch, Platine passt nicht zum Layout Gen2.1.4 |
| Platine startet neu | Netzteil-Strombegrenzung zu knapp oder Spannung unter 20 V |
| Handy-Seite zeigt Gas, Schalter und Spannung live, Modus "BEREIT", aber kein Rad dreht | Die Gaswerte liest der ESP32 selbst, die Spannung kommt aus der Antwort von Platine #0: Wenn sie stimmt, kommen die Befehle an. Dann liegt es an der Motorseite: Motorkabel prüfen (jede Ader Durchgang, zwischen Phase und Hall keiner), mit dem kurzen Original-Kabel gegenprüfen; auf Piepen (Hall-Fehler), Brummen oder Widerstand am Rad achten; Spannung an den Platinen-Klemmen unter Last messen (Akku-BMS kann abschalten). Immer mit freien Rädern. |
| Einstellungen wirken nicht | Werden nur im Stillstand übernommen – Gas los, Räder stehen lassen |
| Leistung plötzlich nur noch ca. 40 % | Wheelie-Kontrolle ein, aber Lagesensor weg (Status "SENSOR WEG") → [Schritt 6](6-wheelie-kontrolle.md#fehlersuche) |

Mehr Messwerte und bekannte Fallen: [Pin-Tabelle](referenz/pin-tabelle-iB-2018-REV1.0.md).
