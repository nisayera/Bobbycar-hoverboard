/*
 * esp32-controller.ino - Gasgriff + Schalter -> zwei Hoverboard-Platinen (Gen2.1.4, Firmware "uartBus")
 *                        mit WLAN-Einstellseite fuers Handy
 *
 * Liest den Hall-Drehgasgriff (YFFS-3S-THROTTLE), den Vor/Rueck-Schalter und den 3-Stufen-Schalter,
 * rechnet mit der getesteten Gas-Logik (throttle.c: Filter, Totzone, Rampen, Fahrstufen,
 * Notabschaltung bei Signalverlust) einen Sollwert aus und schickt ihn per uartBus an Platine #0 und #1.
 *
 * WLAN: Der ESP32 oeffnet ein eigenes WLAN "Bobbycar". Das Start-Passwort steht beim Start im seriellen
 * Monitor (115200 Baud) und ist aus der Chip-Nummer abgeleitet; es kann auf der Seite geaendert werden.
 * Seite: http://192.168.4.1  - Anzeige (Spannung, Strom, Geschwindigkeit, Gas, Stufe) und Einstellungen.
 * Einstellungen werden im ESP32 gespeichert und nur im Stillstand uebernommen. Fahren uebers Handy gibt es nicht.
 *
 * Arduino IDE: Board "ESP32 Dev Module" (Paket esp32 von Espressif). Im selben Ordner muessen liegen:
 * throttle.h, throttle.c (Kopie aus firmware/throttle) und webpage.h.
 *
 * Verdrahtung (ESP32 DevKit, unten anpassbar):
 *   Gasgriff rot (+5 V)   -> 5V/VIN des ESP32
 *   Gasgriff schwarz      -> GND
 *   Gasgriff gruen        -> 10 kOhm -> GPIO34, und GPIO34 -> 10 kOhm -> GND   (0,42..2,1 V am Pin)
 *   Rueckwaerts blau      -> GPIO25,  Rueckwaerts gelb -> GND   (verbunden = rueckwaerts)
 *   Stufe braun           -> GPIO26,  Stufe weiss -> GPIO27, Stufe violett -> GND
 *                            (braun-violett = Stufe 1, offen = Stufe 2, weiss-violett = Stufe 3)
 *   UART zu den Platinen (4-poliger Stecker "GND TX RX 5V"):
 *     GPIO17 (TX2) -> RX von #0 UND #1,  GPIO16 (RX2) -> TX von #0 (TX von #1 frei),  GND -> GND beider
 *     5V der Platinen-Stecker nicht anschliessen.
 *   Reserviert fuer spaeteres Flashen per SWD: GPIO18/19 (#0 DIO/CLK), GPIO21/22 (#1 DIO/CLK).
 *
 * Sicherheit:
 *   - Start und Wiederanlauf nur mit Gas im Leerlauf; Gas ausserhalb des gueltigen Bereichs -> sofort 0.
 *   - Richtungswechsel nur im Stillstand.
 *   - Kalibriermodus auf der Seite: Motoren bekommen 0, solange er aktiv ist.
 *   - Haengt der ESP32 oder faellt er aus, stoppen die Platinen nach 500 ms ohne Befehl von selbst.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "throttle.h"
#include "webpage.h"

// ---------------- feste Einstellungen ----------------
#define PIN_THROTTLE      34
#define PIN_REVERSE       25
#define PIN_GEAR_LOW      26
#define PIN_GEAR_HIGH     27
#define PIN_BUS_RX        16
#define PIN_BUS_TX        17
#define BUS_BAUD          19200
#define SLAVE_LEFT        0
#define SLAVE_RIGHT       1
#define LOOP_MS           20      // 50 Hz
#define SEND_EVERY        2       // 25 Hz pro Platine
#define DEBUG_EVERY_MS    500
#define WSTATE_NORMAL     32
#define WIFI_SSID         "Bobbycar"
#define SETTINGS_VERSION  1

// ---------------- Einstellungen (im ESP32 gespeichert) ----------------
struct Settings {
  uint16_t version;
  uint16_t gear[3];      // Promille je Stufe
  uint16_t reverse;      // Promille rueckwaerts
  uint16_t rampUp;       // ms 0 -> 100 %
  uint16_t rampDown;     // ms 100 % -> 0
  uint16_t deadzone;     // Promille
  uint16_t idleRaw;      // Gas losgelassen (12 Bit bei 3,3 V)
  uint16_t fullRaw;      // Vollgas
  uint8_t  invLeft;
  uint8_t  invRight;
  char     wifiPass[33]; // leer = Start-Passwort aus Chip-Nummer
};

static Settings S;
static Preferences prefs;
static bool pendingApply = false;

static void defaultSettings(Settings &s)
{
  memset(&s, 0, sizeof s);
  s.version = SETTINGS_VERSION;
  s.gear[0] = 500; s.gear[1] = 750; s.gear[2] = 1000;
  s.reverse = 500;
  s.rampUp = 1500; s.rampDown = 800;
  s.deadzone = 50;
  s.idleRaw = 518; s.fullRaw = 2606;
  s.invLeft = 0; s.invRight = 1;
}

static uint16_t clampU(long v, long lo, long hi) { return (uint16_t)(v < lo ? lo : (v > hi ? hi : v)); }

static void sanitize(Settings &s)
{
  for (int i = 0; i < 3; i++) s.gear[i] = clampU(s.gear[i], 50, 1000);
  s.reverse  = clampU(s.reverse, 50, 1000);
  s.rampUp   = clampU(s.rampUp, 200, 10000);
  s.rampDown = clampU(s.rampDown, 100, 5000);
  s.deadzone = clampU(s.deadzone, 0, 200);
  s.idleRaw  = clampU(s.idleRaw, 150, 1500);
  s.fullRaw  = clampU(s.fullRaw, s.idleRaw + 400, 3600);
  s.invLeft  = s.invLeft ? 1 : 0;
  s.invRight = s.invRight ? 1 : 0;
  s.wifiPass[sizeof s.wifiPass - 1] = 0;
}

static void loadSettings()
{
  defaultSettings(S);
  prefs.begin("bbcar", false);
  if (prefs.getBytesLength("cfg") == sizeof(Settings)) {
    Settings t;
    prefs.getBytes("cfg", &t, sizeof t);
    if (t.version == SETTINGS_VERSION) S = t;
  }
  sanitize(S);
}

static void saveSettings() { prefs.putBytes("cfg", &S, sizeof S); }

// ---------------- Gas-Logik ----------------
static throttle_config_t cfg;
static throttle_state_t  st;

static void settingsToConfig(throttle_config_t &c)
{
  throttle_default_config(&c);
  c.gear_permille[0] = S.gear[0];
  c.gear_permille[1] = S.gear[1];
  c.gear_permille[2] = S.gear[2];
  c.reverse_permille = S.reverse;
  c.ramp_up_ms = S.rampUp;
  c.ramp_down_ms = S.rampDown;
  c.deadzone_permille = S.deadzone;
  c.adc_idle_nom = S.idleRaw;
  c.adc_full = S.fullRaw;
  c.adc_fault_low = (uint16_t)max(100, (int)S.idleRaw * 6 / 10);      // ca. 60 % des Leerlaufs
  c.adc_fault_high = (uint16_t)min(4000, (int)S.fullRaw + 400);
}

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
  f[0] = '/'; f[1] = 0; f[2] = slave;
  f[3] = (uint8_t)(speed & 0xFF); f[4] = (uint8_t)((speed >> 8) & 0xFF);
  f[5] = wState;
  uint16_t c = crc16(f, 6);
  f[6] = (uint8_t)(c & 0xFF); f[7] = (uint8_t)(c >> 8);
  Serial2.write(f, sizeof f);
}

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
    tele[sl].speed = (int16_t)(rxBuf[3] | (rxBuf[4] << 8)) / 100.0f;
    tele[sl].volt  = (uint16_t)(rxBuf[5] | (rxBuf[6] << 8)) / 100.0f;
    tele[sl].amp   = (int16_t)(rxBuf[7] | (rxBuf[8] << 8)) / 100.0f;
    tele[sl].odom  = (int32_t)((uint32_t)rxBuf[9] | ((uint32_t)rxBuf[10] << 8) | ((uint32_t)rxBuf[11] << 16) | ((uint32_t)rxBuf[12] << 24));
    tele[sl].ms    = millis();
  }
}

// ---------------- Eingaenge ----------------
static uint16_t readThrottleRaw()
{
  uint32_t mv = 0;
  for (int i = 0; i < 4; i++) mv += analogReadMilliVolts(PIN_THROTTLE);
  mv /= 4;
  uint32_t raw = mv * 4095UL / 3300UL;    // in "12 Bit bei 3,3 V" umrechnen
  return (uint16_t)(raw > 4095 ? 4095 : raw);
}

static uint8_t readGear()
{
  bool low  = digitalRead(PIN_GEAR_LOW)  == LOW;
  bool high = digitalRead(PIN_GEAR_HIGH) == LOW;
  if (low && !high) return 0;
  if (high && !low) return 2;
  return 1;
}

// ---------------- Zustand ----------------
static int16_t  out = 0;
static uint16_t raw = 0;
static uint8_t  gear = 1;
static bool     rev = false;
static bool     calibMode = false;

// ---------------- Webserver ----------------
static WebServer server(80);
static char apPass[33];

static void defaultPassword(char *buf, size_t n)
{
  uint64_t mac = ESP.getEfuseMac();
  snprintf(buf, n, "bobby-%06lX", (unsigned long)((mac >> 24) & 0xFFFFFF));
}

static void sendJson(const String &s) { server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", s); }

static String settingsJson()
{
  char b[400];
  snprintf(b, sizeof b,
           "{\"gear1\":%u,\"gear2\":%u,\"gear3\":%u,\"reverse\":%u,\"rampUp\":%u,\"rampDown\":%u,"
           "\"deadzone\":%u,\"idleRaw\":%u,\"fullRaw\":%u,\"invLeft\":%u,\"invRight\":%u,\"customPass\":%s}",
           S.gear[0], S.gear[1], S.gear[2], S.reverse, S.rampUp, S.rampDown, S.deadzone,
           S.idleRaw, S.fullRaw, S.invLeft, S.invRight, S.wifiPass[0] ? "true" : "false");
  return String(b);
}

static void handleStatus()
{
  uint32_t now = millis();
  const char *mode = calibMode ? "KALIBRIEREN" : (st.mode == TH_RUN ? "BEREIT" : (st.mode == TH_FAULT ? "FEHLER" : "GAS LOSLASSEN"));
  char b[700];
  snprintf(b, sizeof b,
           "{\"mode\":\"%s\",\"raw\":%u,\"gear\":%u,\"rev\":%s,\"out\":%d,\"pending\":%s,\"calib\":%s,"
           "\"t0\":{\"volt\":%.2f,\"amp\":%.2f,\"speed\":%.2f,\"odom\":%ld,\"age\":%lu},"
           "\"t1\":{\"volt\":%.2f,\"amp\":%.2f,\"speed\":%.2f,\"odom\":%ld,\"age\":%lu},\"settings\":",
           mode, raw, gear + 1, rev ? "true" : "false", out, pendingApply ? "true" : "false", calibMode ? "true" : "false",
           tele[0].volt, tele[0].amp, tele[0].speed, (long)tele[0].odom, (unsigned long)(tele[0].ms ? now - tele[0].ms : 999999),
           tele[1].volt, tele[1].amp, tele[1].speed, (long)tele[1].odom, (unsigned long)(tele[1].ms ? now - tele[1].ms : 999999));
  sendJson(String(b) + settingsJson() + "}");
}

static long argL(const char *n, long def) { return server.hasArg(n) ? server.arg(n).toInt() : def; }

static void handleSettings()
{
  Settings t = S;
  // erst als long begrenzen, damit negative/zu grosse Eingaben nicht beim Umwandeln umspringen
  t.gear[0]  = clampU(argL("gear1", t.gear[0]), 50, 1000);
  t.gear[1]  = clampU(argL("gear2", t.gear[1]), 50, 1000);
  t.gear[2]  = clampU(argL("gear3", t.gear[2]), 50, 1000);
  t.reverse  = clampU(argL("reverse", t.reverse), 50, 1000);
  t.rampUp   = clampU(argL("rampUp", t.rampUp), 200, 10000);
  t.rampDown = clampU(argL("rampDown", t.rampDown), 100, 5000);
  t.deadzone = clampU(argL("deadzone", t.deadzone), 0, 200);
  t.invLeft  = argL("invLeft", t.invLeft) ? 1 : 0;
  t.invRight = argL("invRight", t.invRight) ? 1 : 0;
  sanitize(t);
  S = t;
  saveSettings();
  pendingApply = true;
  sendJson("{\"ok\":true,\"msg\":\"gespeichert, wird im Stillstand uebernommen\"}");
}

static void handleCalib()
{
  String what = server.arg("what");
  if (what == "on")  { calibMode = true;  sendJson("{\"ok\":true}"); return; }
  if (what == "off") { calibMode = false; throttle_init(&st, &cfg); sendJson("{\"ok\":true}"); return; }
  if (!calibMode) { sendJson("{\"ok\":false,\"msg\":\"erst Kalibriermodus einschalten\"}"); return; }
  if (what == "idle") {
    if (raw < 150 || raw > 1500) { sendJson("{\"ok\":false,\"msg\":\"Leerlaufwert unplausibel - Gas wirklich losgelassen und angeschlossen?\"}"); return; }
    S.idleRaw = raw;
  } else if (what == "full") {
    if (raw < S.idleRaw + 400 || raw > 3600) { sendJson("{\"ok\":false,\"msg\":\"Vollgaswert unplausibel - Gas ganz aufgedreht?\"}"); return; }
    S.fullRaw = raw;
  } else { sendJson("{\"ok\":false,\"msg\":\"unbekannt\"}"); return; }
  sanitize(S);
  saveSettings();
  pendingApply = true;
  sendJson("{\"ok\":true,\"msg\":\"uebernommen\"}");
}

static void handleDefaults()
{
  char keep[33];
  memcpy(keep, S.wifiPass, sizeof keep);
  defaultSettings(S);
  memcpy(S.wifiPass, keep, sizeof keep);
  saveSettings();
  pendingApply = true;
  sendJson("{\"ok\":true,\"msg\":\"Werkseinstellungen gespeichert\"}");
}

static void handlePassword()
{
  String p = server.arg("pass");
  if (p.length() != 0 && (p.length() < 8 || p.length() > 32)) {
    sendJson("{\"ok\":false,\"msg\":\"Passwort muss 8 bis 32 Zeichen haben (leer = Start-Passwort)\"}");
    return;
  }
  memset(S.wifiPass, 0, sizeof S.wifiPass);
  memcpy(S.wifiPass, p.c_str(), p.length());
  saveSettings();
  sendJson("{\"ok\":true,\"msg\":\"gespeichert - gilt nach dem naechsten Neustart des ESP32\"}");
}

static void setupWeb()
{
  if (S.wifiPass[0]) { strncpy(apPass, S.wifiPass, sizeof apPass - 1); apPass[sizeof apPass - 1] = 0; }
  else defaultPassword(apPass, sizeof apPass);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, apPass);
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", WEBPAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/calib", HTTP_POST, handleCalib);
  server.on("/api/defaults", HTTP_POST, handleDefaults);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.onNotFound([]() { server.send(404, "text/plain", "nicht gefunden"); });
  server.begin();
  Serial.printf("WLAN \"%s\" aktiv, Passwort: %s%s, Seite: http://%s\n", WIFI_SSID, apPass,
                S.wifiPass[0] ? " (eigenes)" : " (Start-Passwort)", WiFi.softAPIP().toString().c_str());
}

// ---------------- Hauptprogramm ----------------
void setup()
{
  Serial.begin(115200);
  Serial2.begin(BUS_BAUD, SERIAL_8N1, PIN_BUS_RX, PIN_BUS_TX);
  pinMode(PIN_REVERSE, INPUT_PULLUP);
  pinMode(PIN_GEAR_LOW, INPUT_PULLUP);
  pinMode(PIN_GEAR_HIGH, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_THROTTLE, ADC_11db);   // Messbereich bis ca. 3,1 V
  loadSettings();
  settingsToConfig(cfg);
  throttle_init(&st, &cfg);
  setupWeb();
  Serial.println("esp32-controller gestartet: Gas erst loslassen, dann Freigabe nach 0,5 s");
}

void loop()
{
  static uint32_t tLast = 0, tDebug = 0;
  static uint8_t sendCount = 0;

  server.handleClient();
  readReplies();

  uint32_t now = millis();
  if (now - tLast < LOOP_MS) return;
  uint16_t dt = (uint16_t)(now - tLast);
  if (dt > 200) dt = 200;
  tLast = now;

  raw = readThrottleRaw();
  rev = digitalRead(PIN_REVERSE) == LOW;
  gear = readGear();

  uint16_t speedAbs = 0;
  if (now - tele[0].ms < 500) speedAbs = (uint16_t)(fabsf(tele[0].speed) * 100.0f);

  // neue Einstellungen nur im Stillstand uebernehmen (Ausgang 0, Rad steht)
  if (pendingApply && out == 0 && speedAbs <= cfg.shift_speed_max) {
    settingsToConfig(cfg);          // st.cfg zeigt auf cfg, Zustand bleibt erhalten
    pendingApply = false;
    Serial.println("Einstellungen uebernommen");
  }

  if (calibMode) {
    out = 0;
    throttle_init(&st, &cfg);       // nach dem Kalibrieren wieder normal mit Leerlauf-Freigabe starten
  } else {
    out = throttle_update(&st, raw, rev, gear, speedAbs, dt);   // -1000..1000
  }

  if (++sendCount >= SEND_EVERY) {
    sendCount = 0;
    sendSpeed(SLAVE_LEFT,  S.invLeft  ? -out : out, WSTATE_NORMAL);
    sendSpeed(SLAVE_RIGHT, S.invRight ? -out : out, WSTATE_NORMAL);
  }

  if (now - tDebug >= DEBUG_EVERY_MS) {
    tDebug = now;
    const char *mode = calibMode ? "KALIB" : (st.mode == TH_RUN ? "RUN" : (st.mode == TH_FAULT ? "FEHLER" : "WARTE"));
    Serial.printf("%s gas_adc=%u stufe=%u rueck=%d soll=%d | #0 %.1fV %.2fA v=%.2f%s\n",
                  mode, raw, gear + 1, rev, out,
                  tele[0].volt, tele[0].amp, tele[0].speed,
                  (now - tele[0].ms < 1000) ? "" : " (keine Antwort)");
  }
}
