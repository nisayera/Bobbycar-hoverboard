/*
 * esp32-controller.ino - Gasgriff + Schalter -> zwei Hoverboard-Platinen (Gen2.1.4, Firmware "uartBus")
 *
 * Liest den Hall-Drehgasgriff (YFFS-3S-THROTTLE), den Vor/Rueck-Schalter und den 3-Stufen-Schalter,
 * rechnet mit der getesteten Gas-Logik (throttle.c: Filter, Totzone, Rampen, Fahrstufen,
 * Notabschaltung bei Signalverlust) einen Sollwert aus und schickt ihn per uartBus an Platine #0 und #1.
 *
 * Arduino IDE: Board "ESP32 Dev Module" (Paket esp32 von Espressif). Die Dateien throttle.h und
 * throttle.c muessen im selben Ordner liegen (Kopie aus firmware/throttle).
 *
 * Verdrahtung (ESP32 DevKit, Standard-Pins, unten anpassbar):
 *   Gasgriff rot (+5 V)   -> 5V/VIN des ESP32 (Griff braucht 5 V)
 *   Gasgriff schwarz      -> GND
 *   Gasgriff gruen        -> 10 kOhm -> GPIO34, und GPIO34 -> 10 kOhm -> GND   (Teiler: 0,42..2,1 V am Pin)
 *   Rueckwaerts blau      -> GPIO25,  Rueckwaerts gelb -> GND   (verbunden = rueckwaerts)
 *   Stufe braun           -> GPIO26,  Stufe weiss -> GPIO27, Stufe violett -> GND
 *                            (braun-violett = Stufe 1, offen = Stufe 2, weiss-violett = Stufe 3)
 *   UART zu den Platinen (4-poliger Stecker "GND TX RX 5V" beider Platinen):
 *     ESP32 GPIO17 (TX2)  -> RX von #0 UND RX von #1
 *     ESP32 GPIO16 (RX2)  -> TX von #0   (TX von #1 bleibt frei, TX-Ausgaenge nie zusammenschalten)
 *     ESP32 GND           -> GND von #0 und #1
 *     5V der Platinen-Stecker: nicht anschliessen
 *
 * Sicherheit:
 *   - Gas ausserhalb des gueltigen Bereichs (Kabel ab, Kurzschluss) -> sofort 0, Wiederanlauf nur mit Gas im Leerlauf.
 *   - Start nur mit Gas im Leerlauf.
 *   - Richtungswechsel nur im Stillstand.
 *   - Haengt der ESP32 oder faellt er aus, stoppen die Platinen nach 500 ms ohne Befehl von selbst.
 */

#include <Arduino.h>
#include "throttle.h"

// ---------------- Einstellungen ----------------
#define PIN_THROTTLE      34      // ADC1-Pin (nur Eingang)
#define PIN_REVERSE       25      // gegen GND = rueckwaerts
#define PIN_GEAR_LOW      26      // gegen GND = Stufe 1
#define PIN_GEAR_HIGH     27      // gegen GND = Stufe 3
#define PIN_BUS_RX        16
#define PIN_BUS_TX        17

#define BUS_BAUD          19200   // uartBus-Firmware der Platinen
#define SLAVE_LEFT        0       // Platine #0
#define SLAVE_RIGHT       1       // Platine #1
#define INVERT_LEFT       false   // je nach Einbau: ein Motor laeuft spiegelverkehrt
#define INVERT_RIGHT      true
#define LOOP_MS           20      // 50 Hz Regelschleife
#define SEND_EVERY        2       // alle 2 Schleifen (25 Hz) an jede Platine senden
#define DEBUG_EVERY_MS    500     // Statusausgabe ueber USB (115200 Baud)

// Board-Status-Bits fuer die LEDs der Platinen (aus der Firmware): 32 = Akku-Anzeige
#define WSTATE_NORMAL     32

// ---------------- uartBus-Protokoll (RoboDurden REMOTE_UARTBUS) ----------------
static uint16_t crc16(const uint8_t *p, int n)
{
  uint16_t crc = 0;
  while (--n >= 0) {
    crc ^= (uint16_t)(*p++) << 8;
    for (uint8_t i = 0; i < 8; i++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

static void sendSpeed(uint8_t slave, int16_t speed, uint8_t wState)
{
  uint8_t f[8];
  f[0] = '/';                       // Start
  f[1] = 0;                         // iDataType 0 = SerialServer2Hover
  f[2] = slave;                     // Ziel-Platine
  f[3] = (uint8_t)(speed & 0xFF);   // int16 little endian
  f[4] = (uint8_t)((speed >> 8) & 0xFF);
  f[5] = wState;
  uint16_t c = crc16(f, 6);
  f[6] = (uint8_t)(c & 0xFF);
  f[7] = (uint8_t)(c >> 8);
  Serial2.write(f, sizeof f);
}

// Antwort der Platine: 0xABCD, iSlave, int16 iSpeed(*100), uint16 iVolt(*100), int16 iAmp(*100), int32 iOdom, crc
#define REPLY_LEN 15
static uint8_t rxBuf[REPLY_LEN];
static uint8_t rxPos = 0;
struct Telemetry { float volt, amp, speed; int32_t odom; uint32_t ms; };
static Telemetry tele[2] = {};

static void readReplies()
{
  while (Serial2.available()) {
    uint8_t b = (uint8_t)Serial2.read();
    if (rxPos == 0 && b != 0xCD) continue;
    if (rxPos == 1 && b != 0xAB) { rxPos = (b == 0xCD) ? 1 : 0; continue; }
    rxBuf[rxPos++] = b;
    if (rxPos < REPLY_LEN) continue;
    rxPos = 0;
    uint16_t c = (uint16_t)rxBuf[13] | ((uint16_t)rxBuf[14] << 8);
    if (c != crc16(rxBuf, 13)) continue;
    uint8_t sl = rxBuf[2];
    if (sl > 1) continue;
    int16_t spd  = (int16_t)(rxBuf[3] | (rxBuf[4] << 8));
    uint16_t vlt = (uint16_t)(rxBuf[5] | (rxBuf[6] << 8));
    int16_t amp  = (int16_t)(rxBuf[7] | (rxBuf[8] << 8));
    int32_t odo  = (int32_t)((uint32_t)rxBuf[9] | ((uint32_t)rxBuf[10] << 8) | ((uint32_t)rxBuf[11] << 16) | ((uint32_t)rxBuf[12] << 24));
    tele[sl].speed = spd / 100.0f;
    tele[sl].volt  = vlt / 100.0f;
    tele[sl].amp   = amp / 100.0f;
    tele[sl].odom  = odo;
    tele[sl].ms    = millis();
  }
}

// ---------------- Eingaenge ----------------
// Gas: in "12-Bit bei 3,3 V"-Einheiten umrechnen, damit die Grenzwerte aus throttle.c gelten
static uint16_t readThrottleRaw()
{
  uint32_t mv = 0;
  for (int i = 0; i < 4; i++) mv += analogReadMilliVolts(PIN_THROTTLE);
  mv /= 4;
  uint32_t raw = mv * 4095UL / 3300UL;
  return (uint16_t)(raw > 4095 ? 4095 : raw);
}

static uint8_t readGear()
{
  bool low  = digitalRead(PIN_GEAR_LOW)  == LOW;
  bool high = digitalRead(PIN_GEAR_HIGH) == LOW;
  if (low && !high) return 0;
  if (high && !low) return 2;
  return 1;   // offen (oder ungueltig: beide) = mittlere Stufe
}

// ---------------- Hauptprogramm ----------------
static throttle_config_t cfg;
static throttle_state_t  st;

void setup()
{
  Serial.begin(115200);
  Serial2.begin(BUS_BAUD, SERIAL_8N1, PIN_BUS_RX, PIN_BUS_TX);
  pinMode(PIN_REVERSE, INPUT_PULLUP);
  pinMode(PIN_GEAR_LOW, INPUT_PULLUP);
  pinMode(PIN_GEAR_HIGH, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_THROTTLE, ADC_11db);   // Messbereich bis ca. 3,1 V
  throttle_default_config(&cfg);
  throttle_init(&st, &cfg);
  Serial.println("esp32-controller gestartet: Gas erst loslassen, dann Freigabe nach 0,5 s");
}

void loop()
{
  static uint32_t tLast = 0, tDebug = 0;
  static uint8_t sendCount = 0;
  static int16_t out = 0;
  static uint16_t raw = 0;

  readReplies();

  uint32_t now = millis();
  if (now - tLast < LOOP_MS) return;
  uint16_t dt = (uint16_t)(now - tLast);
  if (dt > 200) dt = 200;
  tLast = now;

  raw = readThrottleRaw();
  bool rev = digitalRead(PIN_REVERSE) == LOW;
  uint8_t gear = readGear();

  // Stillstand fuer den Richtungswechsel aus der Rueckmeldung von #0 (veraltet = als Stillstand werten,
  // throttle.c wechselt ohnehin nur bei losgelassenem Gas und Ausgang 0)
  uint16_t speedAbs = 0;
  if (now - tele[0].ms < 500) speedAbs = (uint16_t)(fabsf(tele[0].speed) * 100.0f);

  out = throttle_update(&st, raw, rev, gear, speedAbs, dt);   // -1000..1000

  if (++sendCount >= SEND_EVERY) {
    sendCount = 0;
    sendSpeed(SLAVE_LEFT,  INVERT_LEFT  ? -out : out, WSTATE_NORMAL);
    sendSpeed(SLAVE_RIGHT, INVERT_RIGHT ? -out : out, WSTATE_NORMAL);
  }

  if (now - tDebug >= DEBUG_EVERY_MS) {
    tDebug = now;
    const char *mode = st.mode == TH_RUN ? "RUN" : (st.mode == TH_FAULT ? "FEHLER" : "WARTE");
    Serial.printf("%s gas_adc=%u stufe=%u rueck=%d soll=%d | #0 %.1fV %.2fA v=%.2f%s\n",
                  mode, raw, gear + 1, rev, out,
                  tele[0].volt, tele[0].amp, tele[0].speed,
                  (now - tele[0].ms < 1000) ? "" : " (keine Antwort)");
  }
}
