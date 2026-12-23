# Lenkeradapter (Bobbycar)

Ein Teil, das auf die originale Lenkstange des Bobbycars gesteckt wird und einen Lenker mit Vierschrauben-Klemmung trägt. Das Original-Lenkrad kommt ab, die Stange mit der Lenkung bleibt.

Konstruktion: [`cad/lenkeradapter.py`](../cad/lenkeradapter.py) (CadQuery, alle Maße als Parameter oben im Skript). Modelle: `cad/modelle/`.

## Gemessene Eingangsmaße

| Maß | Wert |
|---|---|
| Lenkstange | Ø10 mm, 40 mm sichtbar über der Karosserie |
| Querloch in der Stange (Arretierung) | Ø5 mm, Mitte 22 mm über der Austrittsstelle |
| Neigung der Stange nach hinten | **15°** (geschätzt, bitte nachmessen; Parameter `ALPHA`) |
| Lenker, Mittelstück (Klemmung) | Ø29 mm |
| Lage der Lenkermitte | 80 mm höher und 60 mm weiter vorne als die Stangenspitze (Parameter `UP`, `FWD`) |

## Aufbau

- **Hülse** (Ø28) mit Bohrung Ø10,3, 42,5 mm tief. Die Unterkante ist gerade (senkrecht zur Stange) und beginnt an der Austrittsstelle; der vordere Rand liegt wegen der Neigung etwa 3,6 mm darunter. Unten 9 mm lang aufgeweitet (Ø18) für eine evtl. Manschette am Stangenfuß.
- **Querbolzen M5 × 25** durch das Loch der Stange: Kopf links in einer Senkung, Mutter rechts in einer Sechskanttasche.
- **Gebogenes Rohr** (Ø28, voll) von der Hülse zum Klemmblock, mit Abrundung (6 mm) am Übergang.
- **Klemmblock** um die gleichen 15° gedreht wie die Stange: Die vier Schrauben zeigen nach vorne-oben. Hintere Hälfte mit Sechskanttaschen für 4 × M6-Muttern, Frontplatte mit versenkten Köpfen. Klemmbohrung Ø29,2, Spalt 0,6 mm.
- **Schrauben Klemmung:** 4 × M6 × 35 (oder 40) mit 4 Muttern M6.

## Dateien

| Teil | Datei |
|---|---|
| Körper (Hülse, Rohr, hintere Klemmhälfte), liegend ausgerichtet | `cad/modelle/Lenkeradapter-Koerper.stl/.step` |
| Frontplatte, Vorderseite nach unten | `cad/modelle/Lenkeradapter-Frontplatte.stl/.step` |
| Passprobe (nur die Hülse, kurzer Druck) | `cad/modelle/Lenkeradapter-Pruefhuelse.stl/.step` |

Körper und Frontplatte gehören als Paar zusammen. Neu erzeugen: `python3 cad/lenkeradapter.py <Ausgabeordner> [Neigung_in_Grad]` (braucht `cadquery`).

## Druck

PETG oder ASA, mindestens 6 Wände, mindestens 60 % Füllung. Körper liegend (STL ist so ausgerichtet) mit Stützen unter Hülse und Rohr, damit die Schichten in Biegerichtung laufen. Er passt mit 80 × 150 × 59 mm auf den Bambu Lab A1 Mini. **Zuerst die Passprobe drucken** und von Hand auf der Stange durchlenken.

## Stand und Vorsicht

Nur am Rechner geprüft (keine Überschneidung mit Stange, Bolzen, Lenker und Schrauben; Muttern lassen sich von hinten einsetzen; Netz wasserdicht), noch nicht gedruckt und nicht am Bobbycar erprobt. Der Hebel von der Stange bis zum Lenker beträgt rund 13 cm: vor der ersten Fahrt mit voller Kraft von Hand belasten und auf Knacken, Spiel und Risse achten. Das ist ein tragendes Teil an der Lenkung.

Offen: Neigungswinkel nachmessen; prüfen, ob der vordere Hülsenrand die Karosserie berührt; ob die Karosserie dort eine Manschette trägt.
