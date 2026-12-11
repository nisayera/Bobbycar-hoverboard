# uartBus-Protokoll (RoboDurden REMOTE_UARTBUS)

Gilt für die Firmware "hoverboard 2.1.4 single uartBus #0/#1". 19200 Baud, 8N1, alle Mehrbyte-Werte little-endian. Umsetzung: `sendSpeed()` und `readReplies()` in [`esp32-controller.ino`](../firmware/esp32-controller/esp32-controller.ino), dasselbe in Python in `tools/bridge/bridge.py` und `tools/esp32-sim/esp32_sim.py`.

## Befehl an die Platine (8 Byte)

| Byte | Inhalt |
|---|---|
| 0 | `'/'` (0x2F) |
| 1 | 0 |
| 2 | Teilnehmer-Nummer (0 oder 1) |
| 3-4 | Sollwert `int16`, -1000 … +1000 |
| 5 | Zustand `uint8` (32 = normal) |
| 6-7 | CRC16 über Byte 0-5 |

Der ESP32 schickt jeder Platine 25 Befehle pro Sekunde. Ohne Befehl für 500 ms stoppt die Platine.

## Antwort der Platine (15 Byte)

| Byte | Inhalt |
|---|---|
| 0-1 | 0xCD 0xAB |
| 2 | Teilnehmer-Nummer |
| 3-4 | Drehzahl `int16` / 100 |
| 5-6 | Spannung `uint16` / 100 → Volt |
| 7-8 | Strom `int16` / 100 → Ampere |
| 9-12 | Wegzähler `int32` |
| 13-14 | CRC16 über Byte 0-12 |

## CRC16

CRC-16/XMODEM: Polynom 0x1021, Startwert 0, keine Spiegelung, kein Abschluss-XOR. Wird low-byte zuerst übertragen.

```c
uint16_t crc = 0;
for (int i = 0; i < n; i++) {
  crc ^= (uint16_t)p[i] << 8;
  for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : (crc << 1);
}
```
