# 3. Verdrahtung

## Übersicht

![Gesamtverdrahtung: Akku, DC-DC, ESP32, Gasgriff, Sensor, Platinen und Motoren](bilder/gesamtverdrahtung.svg)

Dasselbe als Ablaufdiagramm:

```mermaid
flowchart LR
    AKKU["Akku 36 V<br/>(Sicherung + Schalter)"] --> P0["Platine #0"]
    AKKU --> P1["Platine #1"]
    AKKU --> DCDC["DC-DC 36 V → 5 V"]
    DCDC -->|5 V| ESP["ESP32"]
    GAS["Gasgriff<br/>+ Schalter"] --> ESP
    IMU["Lagesensor MPU-6050<br/>(optional)"] -->|"I2C GPIO13/14"| ESP
    ESP -->|"GPIO17 TX → RX"| P0
    ESP -->|"GPIO17 TX → RX"| P1
    P0 -->|"TX → GPIO16 RX"| ESP
    P0 --> M0["Motor links"]
    P1 --> M1["Motor rechts"]
```

Alle GND-Verbindungen (Akku-Minus, beide Platinen, ESP32, Gasgriff) sind gemeinsam.

## Gasgriff YFFS-3S-THROTTLE

Der Griff hat drei Stecker:

| Stecker | Ader | Bedeutung |
|---|---|---|
| Gas | rot | +5 V |
| | schwarz | GND |
| | grün | Signal: 0,835 V losgelassen, 4,2 V Vollgas |
| Vor/Rück | blau + gelb | verbunden = **rückwärts** |
| 3 Stufen | violett | gemeinsames GND |
| | braun | braun–violett verbunden = **Stufe 1** (schwächste) |
| | weiß | weiß–violett verbunden = **Stufe 3**; keins verbunden = Stufe 2 |

## ESP32-Anschlüsse

![ESP32-Pinbelegung](bilder/esp32-pinbelegung.svg)

| ESP32 | Verbunden mit |
|---|---|
| 5V / VIN | Gasgriff rot; im Fahrzeug Ausgang des DC-DC-Wandlers |
| GND | Gasgriff schwarz, gelb, violett; GND beider Platinen; DC-DC-Minus |
| **GPIO34** | Mitte des Spannungsteilers: Gasgriff grün → 10 kΩ → GPIO34 → 10 kΩ → GND |
| **GPIO25** | Rückwärts blau |
| **GPIO26** | Stufe braun |
| **GPIO27** | Stufe weiß |
| **GPIO17** (TX2) | RX von Platine #0 **und** #1 |
| **GPIO16** (RX2) | TX von Platine **#0** (TX von #1 bleibt frei) |
| **GPIO13** | SDA des Lagesensors (optional, [Wheelie-Kontrolle](6-wheelie-kontrolle.md)) |
| **GPIO14** | SCL des Lagesensors (optional); VCC des Sensors an **3V3** |
| **GPIO32** | Piezo-Summer nach GND (optional): Doppelton = scharf, ein langer Ton = gesperrt, 3 kurze = abgelehnt; außerdem Startmelodie (3 Töne aufwärts) beim Einschalten, beim Flashen einer Platine zwei Töne aufwärts, danach Fanfare (fertig) oder zwei tiefe Töne (Fehler) |
| **GPIO18 / GPIO19** | optional: SWDIO / SWCLK von Platine **#0** (GD32 Pin 34 / 37) zum Flashen über den ESP32 ([2.7](2-platinen-flashen.md#27-später-updates-über-den-esp32-ohne-st-link)) |
| **GPIO21 / GPIO22** | optional: SWDIO / SWCLK von Platine **#1** |

Die Pin-Reihenfolge im Bild gilt für das übliche 30-polige ESP32-DevKit (USB unten). Bei anderen Boards zählt die Beschriftung auf der Platine.

Die Schalter-Eingänge nutzen die internen Pull-ups des ESP32, es braucht keine weiteren Widerstände.

**Warum der Spannungsteiler?** Das Gas-Signal geht bis 4,2 V, der ESP32 verträgt nur 3,3 V. Mit 2 × 10 kΩ liegen 0,42-2,1 V am Pin.

## Platinen-Stecker (4-polig, "GND TX RX 5V")

| Stecker | ESP32 |
|---|---|
| GND | GND |
| TX | nur bei #0: GPIO16 |
| RX | GPIO17 (bei beiden) |
| 5V | **nicht anschließen** (führt nur Spannung, solange der Taster gedrückt ist) |

**Antwortet die Platine nicht** (Handy-Seite zeigt "keine Antwort"), sind TX und RX am Stecker vertauscht: Die Beschriftung am Platinen-Stecker kann je nach Kabel aus Sicht der Platine oder der Fernbedienung gemeint sein. Dann die beiden Adern am ESP32 (GPIO16 und GPIO17) tauschen. Beim ersten Aufbau war das nötig; danach liefen beide Platinen.

Die TX-Ausgänge der beiden Platinen dürfen nicht zusammengeschaltet werden. Deshalb kommen Rückmeldungen (Spannung, Strom, Drehzahl) beim ESP32 nur von #0 an; auf der Handy-Seite steht bei "Antwort #0 / #1" für #1 deshalb "nie".

Das alte Master-Slave-Kabel zwischen den Platinen wird nicht mehr gebraucht.

## Motoren und Strom

- Motor-Phasen (3 dicke Kabel) und Hall-Stecker (5-polig) wie im Original an die Platinen.
- Akku-Plus über Sicherung und Hauptschalter an beide Platinen und an den DC-DC-Wandler.
- Ein/Aus: die Platinen halten sich nach Druck auf den Original-Taster selbst (Selbsthaltung PA3). Für Tests kann J1 mit einem Jumper überbrückt werden – dann sind sie an, solange Spannung anliegt. Soll der Motor dabei laufen, braucht es die [J1-Variante der Firmware](2-platinen-flashen.md#28-j1-dauerhaft-gebrückt).

## SWD-Leitungen zum Flashen (optional)

![SWD-Verkabelung](bilder/swd-verkabelung.svg)

Die Platinen haben oft schon eine SWD-Leiste mit 3V3, CLK, DIO und GND. Daran kommen nur CLK, DIO und GND zum ESP32, **kein 3V3**. Einzelheiten und Ablauf: [2.7](2-platinen-flashen.md#27-später-updates-über-den-esp32-ohne-st-link).

Weiter mit [4. ESP32 einrichten](4-esp32-einrichten.md).
