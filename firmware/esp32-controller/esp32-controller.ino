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
 * Wheelie-Kontrolle (optional): Lagesensor MPU-6050 (GY-521) misst die Neigung (wheelie.c). Ab Werk AUS.
 *   Modus "Verhindern": hebt die Front beim Gasgeben ab, wird vorwaerts Leistung weggenommen.
 *   Modus "Halten":     Front mit Gas hochziehen, der ESP32 haelt sie auf dem Zielwinkel. Das Gas bleibt
 *                       die Obergrenze - loslassen = Front kommt runter.
 *
 * Platinen flashen (optional): Der ESP32 spricht SWD selbst (swdflash.c). Auf der Seite unter "System"
 * eine .bin hochladen, Platine waehlen, flashen. Nur im Stillstand, Motoren bekommen dabei 0.
 *
 * Arduino IDE: Board "ESP32 Dev Module" (Paket esp32 von Espressif). Im selben Ordner muessen liegen:
 * throttle.h, throttle.c (Kopie aus firmware/throttle), wheelie.h, wheelie.c (Kopie aus firmware/wheelie),
 * swdflash.h, swdflash.c (Kopie aus firmware/swdflash) und webpage.h. Keine zusaetzlichen Bibliotheken noetig.
 *
 * Verdrahtung (ESP32 DevKit, unten anpassbar):
 *   Gasgriff rot (+5 V)   -> 5V/VIN des ESP32
 *   Gasgriff schwarz      -> GND
 *   Gasgriff gruen        -> 10 kOhm -> GPIO34, und GPIO34 -> 10 kOhm -> GND   (0,42..2,1 V am Pin)
 *   Rueckwaerts blau      -> GPIO25,  Rueckwaerts gelb -> GND   (verbunden = rueckwaerts)
 *   Stufe braun           -> GPIO26,  Stufe weiss -> GPIO27, Stufe violett -> GND
 *                            (braun-violett = Stufe 1, offen = Stufe 2, weiss-violett = Stufe 3)
 *   Piezo-Summer -> GPIO32 und GND (optional)
 *   Fahrfreigabe (scharf/gesperrt): kein Taster, sondern Knopf auf der Handy-Seite
 *   UART zu den Platinen (4-poliger Stecker "GND TX RX 5V"):
 *     GPIO17 (TX2) -> RX von #0 UND #1,  GPIO16 (RX2) -> TX von #0 (TX von #1 frei),  GND -> GND beider
 *     5V der Platinen-Stecker nicht anschliessen.
 *   Lagesensor MPU-6050 (GY-521, optional): VCC -> 3V3, GND -> GND, SDA -> GPIO13, SCL -> GPIO14
 *     (AD0 offen oder GND = Adresse 0x68). Flach und fest am Rahmen, Bauteilseite oben; welche Achse
 *     nach vorn zeigt, wird auf der Seite eingestellt (Aufdruck X/Y auf dem Modul).
 *   SWD zum Flashen der Platinen (optional): #0 SWDIO -> GPIO18, SWCLK -> GPIO19;
 *     #1 SWDIO -> GPIO21, SWCLK -> GPIO22 (am GD32: SWDIO = Pin 34 / PA13, SWCLK = Pin 37 / PA14).
 *   Reserviert fuer spaeteres Flashen per SWD: GPIO18/19 (#0 DIO/CLK), GPIO21/22 (#1 DIO/CLK).
 *
 * Sicherheit:
 *   - Start und Wiederanlauf nur mit Gas im Leerlauf; Gas ausserhalb des gueltigen Bereichs -> sofort 0.
 *   - Richtungswechsel nur im Stillstand.
 *   - Kalibriermodus auf der Seite: Motoren bekommen 0, solange er aktiv ist.
 *   - Haengt der ESP32 oder faellt er aus, stoppen die Platinen nach 500 ms ohne Befehl von selbst.
 *   - Wheelie-Kontrolle: Front hoch -> vorwaerts weniger Leistung; umgekippt -> 0. Faellt der Sensor bei
 *     eingeschalteter Kontrolle aus, wird die Leistung sanft auf 40 % begrenzt.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <stddef.h>
#include "throttle.h"
#include "wheelie.h"
#include "swdflash.h"
#include "webpage.h"

// Ton fuer den Summer (vor allen Funktionen, damit die automatischen Arduino-Prototypen den Typ kennen)
struct Note { uint16_t hz; uint16_t ms; };   // hz 0 = Pause
#define N_(hz, ms) { (hz), (ms) }

// ---------------- feste Einstellungen ----------------
#define PIN_THROTTLE      34
#define PIN_REVERSE       25
#define PIN_GEAR_LOW      26
#define PIN_GEAR_HIGH     27
#define PIN_BUZZER        32      // Piezo-Summer (passiv, von der Motorplatine, oder aktiv) nach GND; ohne Summer passiert nichts
#define PIN_BUS_RX        16
#define PIN_BUS_TX        17
#define PIN_IMU_SDA       13
#define PIN_IMU_SCL       14
#define IMU_ADDR          0x68
#define PIN_SWD0_DIO      18
#define PIN_SWD0_CLK      19
#define PIN_SWD1_DIO      21
#define PIN_SWD1_CLK      22
#define FLASH_MAX_BYTES   65536   // GD32F130C8: 64 KB
#define BUS_BAUD          19200
#define SLAVE_LEFT        0
#define SLAVE_RIGHT       1
#define LOOP_MS           20      // 50 Hz
#define SEND_EVERY        2       // 25 Hz pro Platine
#define DEBUG_EVERY_MS    500
#define WSTATE_NORMAL     32
#define WSTATE_DISABLE    64   // Platine gibt die Motoren frei (Freilauf), siehe COAST_ON_RELEASE

// Freilauf statt Bremsen: Gas losgelassen oder gesperrt -> Sollwert sofort 0 und die Platinen bekommen das Disable-Bit.
// Es gibt dann keine Bremsrampe und keinen Nullsollwert, der die Motoren aktiv bremst (Rueckspeisung in den Akku).
// 0 = altes Verhalten (Rampe nach unten, Sollwert 0 haelt die Motoren).
#define COAST_ON_RELEASE  1
#define WIFI_SSID         "Bobbycar"
#define SETTINGS_VERSION  3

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
  // ab Version 2: Wheelie-Kontrolle
  uint8_t  whOn;         // 0/1
  uint8_t  whAxis;       // 0 = +X, 1 = -X, 2 = +Y, 3 = -Y zeigt nach vorn
  uint16_t whStart;      // Zehntel Grad: ab hier begrenzen
  uint16_t whFull;       // Zehntel Grad: hier vorwaerts 0
  uint16_t whRecover;    // ms: Freigabe nach dem Aufsetzen
  int16_t  whOffset;     // Hundertstel Grad: Nullpunkt (waagerecht)
  // ab Version 3: Modus Halten
  uint8_t  whMode;       // 0 = Verhindern, 1 = Halten
  uint8_t  whPad;
  uint16_t whTarget;     // Zehntel Grad: Zielwinkel beim Halten
  uint16_t whKp;         // Promille pro Grad
  uint16_t whKi;         // Promille pro Grad und Sekunde
  uint16_t whKd;         // Promille pro Grad/s
  uint16_t whBrake;      // Promille: so viel darf beim Ueberziehen gebremst werden (0 = nie)
};

// Aufbau der Version 2 (= Anfang von Version 3)
struct SettingsV2 {
  uint16_t version; uint16_t gear[3]; uint16_t reverse, rampUp, rampDown, deadzone, idleRaw, fullRaw;
  uint8_t invLeft, invRight; char wifiPass[33];
  uint8_t whOn, whAxis; uint16_t whStart, whFull, whRecover; int16_t whOffset;
};
static_assert(offsetof(Settings, whMode) == sizeof(SettingsV2), "Version 2 muss der Anfang von Version 3 sein");

// Aufbau der Version 1 (zum Uebernehmen alter Einstellungen nach dem Update)
struct SettingsV1 {
  uint16_t version; uint16_t gear[3]; uint16_t reverse, rampUp, rampDown, deadzone, idleRaw, fullRaw;
  uint8_t invLeft, invRight; char wifiPass[33];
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
  s.whOn = 0; s.whAxis = 0;
  s.whStart = 40; s.whFull = 120; s.whRecover = 800;
  s.whOffset = 0;
  s.whMode = 0; s.whTarget = 150;
  s.whKp = 60; s.whKi = 60; s.whKd = 12; s.whBrake = 0;
}

static uint16_t clampU(long v, long lo, long hi) { return (uint16_t)(v < lo ? lo : (v > hi ? hi : v)); }

// Keine Wertegrenzen: alles ist frei einstellbar. Begrenzt wird nur, was sonst den Sketch selbst
// zum Absturz oder zu falscher Richtung bringen wuerde (Division durch null, Wertebereich der Typen).
static void sanitize(Settings &s)
{
  s.deadzone = s.deadzone > 999 ? 999 : s.deadzone;           // sonst Division durch null in der Gas-Skalierung
  s.idleRaw  = s.idleRaw > 4095 ? 4095 : s.idleRaw;           // 12-Bit-ADC
  if (s.fullRaw <= s.idleRaw) s.fullRaw = s.idleRaw + 1;      // Gasweg muss eine Spanne haben
  s.invLeft  = s.invLeft ? 1 : 0;
  s.invRight = s.invRight ? 1 : 0;
  s.wifiPass[sizeof s.wifiPass - 1] = 0;
  s.whOn      = s.whOn ? 1 : 0;
  s.whAxis    = s.whAxis > 3 ? 0 : s.whAxis;
  if (s.whFull <= s.whStart) s.whFull = s.whStart + 1;
  s.whOffset  = (int16_t)(s.whOffset < -3000 ? -3000 : (s.whOffset > 3000 ? 3000 : s.whOffset));
  s.whMode    = s.whMode ? 1 : 0;
  s.whPad     = 0;
}

static void loadSettings()
{
  defaultSettings(S);
  prefs.begin("bbcar", false);
  if (prefs.getBytesLength("cfg") == sizeof(Settings)) {
    Settings t;
    prefs.getBytes("cfg", &t, sizeof t);
    if (t.version == SETTINGS_VERSION) S = t;
  } else if (prefs.getBytesLength("cfg") == sizeof(SettingsV2)) {
    SettingsV2 o;                                  // Update von Version 2: alles uebernehmen, Halten ab Werk
    prefs.getBytes("cfg", &o, sizeof o);
    if (o.version == 2) {
      memcpy(&S, &o, sizeof o);
      S.version = SETTINGS_VERSION;
    }
  } else if (prefs.getBytesLength("cfg") == sizeof(SettingsV1)) {
    SettingsV1 o;                                  // Update von Version 1: alles uebernehmen, Wheelie ab Werk
    prefs.getBytes("cfg", &o, sizeof o);
    if (o.version == 1) {
      memcpy(S.gear, o.gear, sizeof S.gear);
      S.reverse = o.reverse; S.rampUp = o.rampUp; S.rampDown = o.rampDown; S.deadzone = o.deadzone;
      S.idleRaw = o.idleRaw; S.fullRaw = o.fullRaw; S.invLeft = o.invLeft; S.invRight = o.invRight;
      memcpy(S.wifiPass, o.wifiPass, sizeof S.wifiPass);
    }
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

// ---------------- Wheelie-Kontrolle ----------------
static wheelie_config_t wcfg;
static wheelie_state_t  wst;

static void settingsToWheelie(wheelie_config_t &c)
{
  wheelie_default_config(&c);
  c.enabled    = S.whOn != 0;
  c.axis       = S.whAxis;
  c.start_deg  = S.whStart / 10.0f;
  c.full_deg   = S.whFull / 10.0f;
  c.recover_ms = S.whRecover;
  c.mode       = S.whMode;
  c.target_deg = S.whTarget / 10.0f;
  c.kp         = S.whKp;
  c.ki         = S.whKi;
  c.kd         = S.whKd;
  c.brake_permille = S.whBrake;
  if (c.mode == WH_MODE_HOLD && c.start_deg > c.target_deg - 2.0f) c.start_deg = c.target_deg - 2.0f;
}

// MPU-6050 direkt ueber I2C (keine Bibliothek noetig)
static bool imuFound = false;
static uint32_t imuRetryMs = 0;

static bool imuWrite(uint8_t reg, uint8_t val)
{
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool imuBegin()
{
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(0x75);                                  // WHO_AM_I
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)IMU_ADDR, (uint8_t)1) != 1) return false;
  uint8_t who = (uint8_t)Wire.read();
  if (who == 0x00 || who == 0xFF) return false;      // 0x68 beim Original, Nachbauten melden oft anderes
  return imuWrite(0x6B, 0x00)        // aufwecken, interner Takt
      && imuWrite(0x1A, 0x03)        // Tiefpass ca. 44 Hz (Motor-Vibrationen)
      && imuWrite(0x1B, 0x08)        // Kreisel +-500 Grad/s -> 65,5 LSB pro Grad/s
      && imuWrite(0x1C, 0x08);       // Beschleunigung +-4 g -> 8192 LSB pro g
}

static bool imuRead(wheelie_imu_t &m)
{
  uint8_t b[14];
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(0x3B);                                  // ACCEL_XOUT_H, danach Temp und Kreisel
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)IMU_ADDR, (uint8_t)14) != 14) return false;
  for (int i = 0; i < 14; i++) b[i] = (uint8_t)Wire.read();
  auto v = [&](int i) { return (int16_t)((b[i] << 8) | b[i + 1]); };
  m.ax = v(0) / 8192.0f;  m.ay = v(2) / 8192.0f;  m.az = v(4) / 8192.0f;
  m.gx = v(8) / 65.5f;    m.gy = v(10) / 65.5f;   m.gz = v(12) / 65.5f;
  return true;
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

// Beschleunigung aus der Raddrehzahl von #0 (Anzeige "km/h laut Platine"), in g, geglaettet
static float wheelAccG = 0;
static void updateWheelAcc(uint32_t now)
{
  static uint32_t lastMs = 0;
  static float lastV = 0;
  if (tele[0].ms == lastMs) {                        // keine neue Antwort
    if (now - tele[0].ms > 300) wheelAccG = 0;
    return;
  }
  float v = (S.invLeft ? -tele[0].speed : tele[0].speed) / 3.6f;   // m/s, + = vorwaerts
  if (lastMs && tele[0].ms - lastMs < 300) {
    float a = (v - lastV) / ((tele[0].ms - lastMs) / 1000.0f) / 9.81f;
    if (a > 0.6f) a = 0.6f;
    if (a < -0.6f) a = -0.6f;
    wheelAccG += (a - wheelAccG) * 0.3f;
  }
  lastMs = tele[0].ms;
  lastV = v;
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
static bool     armed = false;     // Fahrfreigabe (Handy-Seite), nach jedem Start gesperrt
static int16_t  cmd = 0;           // tatsaechlich gesendeter Sollwert (bei gesperrt: weich auf 0)

// ---------------- Summer (nicht blockierend, Toene als Folge aus Frequenz und Dauer) ----------------
#define BUZZER_HZ 2700   // Piezo der Motorplatine ist meist passiv: braucht Rechteck, hier per LEDC
static void buzzerTone(uint16_t hz)   // 0 = still
{
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_BUZZER, hz);
#else
  ledcWriteTone(0, hz);
#endif
}
static void buzzerInit()
{
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, BUZZER_HZ, 8);
#else
  ledcSetup(0, BUZZER_HZ, 8); ledcAttachPin(PIN_BUZZER, 0);
#endif
  buzzerTone(0);
}

// Ein aktiver Summer gibt immer seine feste Tonhoehe aus; die Muster bleiben ueber Laenge und Pausen unterscheidbar.
static const Note BEEP_ARM[]    = { N_(BUZZER_HZ,120), N_(0,90), N_(BUZZER_HZ,120) };   // Doppelton = scharf
static const Note BEEP_DISARM[] = { N_(BUZZER_HZ,450) };                                 // ein langer Ton = gesperrt
static const Note BEEP_REFUSE[] = { N_(BUZZER_HZ,60), N_(0,60), N_(BUZZER_HZ,60), N_(0,60), N_(BUZZER_HZ,60) };   // dreimal kurz = abgelehnt/Fehler
static const Note BEEP_BOOT[]   = { N_(2093,90), N_(0,30), N_(2637,90), N_(0,30), N_(3136,160) };                // aufsteigend = ESP32 gestartet
static const Note BEEP_FLASH_START[] = { N_(2093,110), N_(3136,110) };                                           // zwei Toene aufwaerts = Flashen laeuft
static const Note BEEP_FLASH_OK[]    = { N_(2093,90), N_(0,30), N_(2637,90), N_(0,30), N_(3136,90), N_(0,30), N_(4186,260) };   // Fanfare = Platine fertig
static const Note BEEP_FLASH_FAIL[]  = { N_(1568,250), N_(0,60), N_(1047,500) };                                 // tief abwaerts = Flashen fehlgeschlagen
static const Note *beepSeq = nullptr;
static uint8_t  beepLen = 0, beepIdx = 0;
static uint32_t beepT = 0;

static void beepStart(const Note *seq, uint8_t n)
{
  beepSeq = seq; beepLen = n; beepIdx = 0; beepT = millis();
  buzzerTone(seq[0].hz);
}
#define BEEP(seq) beepStart(seq, (uint8_t)(sizeof(seq) / sizeof((seq)[0])))

static void beepTick(uint32_t now)
{
  if (!beepSeq || now - beepT < beepSeq[beepIdx].ms) return;
  beepT = now;
  if (++beepIdx >= beepLen) { buzzerTone(0); beepSeq = nullptr; return; }
  buzzerTone(beepSeq[beepIdx].hz);
}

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
  char b[700];
  snprintf(b, sizeof b,
           "{\"gear1\":%u,\"gear2\":%u,\"gear3\":%u,\"reverse\":%u,\"rampUp\":%u,\"rampDown\":%u,"
           "\"deadzone\":%u,\"idleRaw\":%u,\"fullRaw\":%u,\"invLeft\":%u,\"invRight\":%u,\"customPass\":%s,"
           "\"whOn\":%u,\"whAxis\":%u,\"whStart\":%u,\"whFull\":%u,\"whRecover\":%u,\"whOffset\":%d,"
           "\"whMode\":%u,\"whTarget\":%u,\"whKp\":%u,\"whKi\":%u,\"whKd\":%u,\"whBrake\":%u}",
           S.gear[0], S.gear[1], S.gear[2], S.reverse, S.rampUp, S.rampDown, S.deadzone,
           S.idleRaw, S.fullRaw, S.invLeft, S.invRight, S.wifiPass[0] ? "true" : "false",
           S.whOn, S.whAxis, S.whStart, S.whFull, S.whRecover, S.whOffset,
           S.whMode, S.whTarget, S.whKp, S.whKi, S.whKd, S.whBrake);
  return String(b);
}

// ---------------- Platinen flashen (SWD) ----------------
struct SwdPins { uint8_t dio, clk; };
static SwdPins swdPins[2] = { { PIN_SWD0_DIO, PIN_SWD0_CLK }, { PIN_SWD1_DIO, PIN_SWD1_CLK } };

static void swClk(void *c, int l)  { digitalWrite(((SwdPins *)c)->clk, l ? HIGH : LOW); }
static void swOut(void *c, int l)  { digitalWrite(((SwdPins *)c)->dio, l ? HIGH : LOW); }
static void swDir(void *c, int o)  { pinMode(((SwdPins *)c)->dio, o ? OUTPUT : INPUT_PULLUP); }
static int  swIn(void *c)          { return digitalRead(((SwdPins *)c)->dio) == HIGH; }
static void swDelay(void *)        { delayMicroseconds(1); }

static flash_job_t fjob;
static bool     flashActive = false;
static int      flashBoard = -1;
static uint8_t *flashBuf = NULL;
static uint32_t flashLen = 0;
static bool     flashOverflow = false;

static swd_io_t swdIo(int board)
{
  swd_io_t io = { swClk, swOut, swDir, swIn, swDelay, &swdPins[board] };
  return io;
}

static void swdPinsOn(int board)
{
  pinMode(swdPins[board].clk, OUTPUT);
  digitalWrite(swdPins[board].clk, LOW);
  pinMode(swdPins[board].dio, INPUT_PULLUP);
}

static void swdPinsOff(int board)
{
  pinMode(swdPins[board].clk, INPUT);           // hochohmig: stoert die Platine im Betrieb nicht
  pinMode(swdPins[board].dio, INPUT);
}

static void freeFlashBuf()
{
  if (flashBuf) free(flashBuf);
  flashBuf = NULL;
  flashLen = 0;
}

static bool standstill();

static const char *flashBlocked()
{
  if (flashActive) return "Flashen laeuft schon";
  if (calibMode) return "erst Kalibrieren beenden";
  if (out != 0 || !standstill()) return "nur im Stillstand (Gas los, Raeder stehen)";
  return NULL;
}

static void handleFlashUpload()
{
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    if (flashActive) return;
    freeFlashBuf();
    flashOverflow = false;
    flashBuf = (uint8_t *)malloc(FLASH_MAX_BYTES);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (flashActive || !flashBuf) return;
    if (flashLen + up.currentSize > FLASH_MAX_BYTES) { flashOverflow = true; return; }
    memcpy(flashBuf + flashLen, up.buf, up.currentSize);
    flashLen += up.currentSize;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (!flashActive) freeFlashBuf();
  }
}

static void flashReply(bool ok, const char *msg)
{
  char b[200];
  snprintf(b, sizeof b, "{\"ok\":%s,\"msg\":\"%s\"}", ok ? "true" : "false", msg);
  sendJson(b);
}

static void handleFlashStart()
{
  long board = server.hasArg("board") ? server.arg("board").toInt() : -1;
  const char *why = flashBlocked();
  if (why) { if (!flashActive) freeFlashBuf(); flashReply(false, why); return; }
  if (board != 0 && board != 1) { freeFlashBuf(); flashReply(false, "Platine 0 oder 1 waehlen"); return; }
  if (!flashBuf) { flashReply(false, "keine Datei empfangen (zu wenig Speicher?)"); return; }
  if (flashOverflow) { freeFlashBuf(); flashReply(false, "Datei zu gross (max. 64 KB)"); return; }
  swd_io_t io = swdIo((int)board);
  if (!flash_job_start(&fjob, &io, flashBuf, flashLen)) { freeFlashBuf(); flashReply(false, fjob.msg); return; }
  swdPinsOn((int)board);
  flashBoard = (int)board;
  flashActive = true;
  BEEP(BEEP_FLASH_START);
  Serial.printf("Flashen Platine #%ld gestartet, %lu Bytes\n", board, (unsigned long)flashLen);
  flashReply(true, "Flashen gestartet");
}

static void handleFlashProbe()
{
  long board = server.hasArg("board") ? server.arg("board").toInt() : -1;
  const char *why = flashBlocked();
  if (why) { flashReply(false, why); return; }
  if (board != 0 && board != 1) { flashReply(false, "Platine 0 oder 1 waehlen"); return; }
  flash_job_t t;
  swd_io_t io = swdIo((int)board);
  swdPinsOn((int)board);
  bool ok = flash_probe(&t, &io);
  swdPinsOff((int)board);
  flashReply(ok, t.msg);
}

// ein Stueck Flash-Arbeit pro Durchlauf; true = Flashen aktiv (Motoren bekommen 0)
static bool flashService()
{
  if (!flashActive) return false;
  if (!flash_job_step(&fjob)) {
    swdPinsOff(flashBoard);
    freeFlashBuf();
    flashActive = false;
    if (fjob.state == FJ_DONE) BEEP(BEEP_FLASH_OK); else BEEP(BEEP_FLASH_FAIL);
    Serial.printf("Flashen Platine #%d: %s\n", flashBoard, fjob.msg);
  }
  return true;
}

// Fahrfreigabe in Software (Handy-Seite). Scharf nur mit Gas im Leerlauf und ohne Fehler, Sperren geht immer.
// req: 1 = scharf, 0 = gesperrt, -1 = umschalten. Rueckgabe: nullptr = ok, sonst Grund der Ablehnung.
static const char *setArmed(int req)
{
  bool want = req < 0 ? !armed : (req != 0);
  if (!want) {
    if (armed) { armed = false; BEEP(BEEP_DISARM); Serial.println("GESPERRT (Handy-Seite)"); }
    return nullptr;
  }
  if (armed) return nullptr;
  if (!flashActive && !calibMode && st.mode == TH_RUN && out == 0) {
    armed = true; BEEP(BEEP_ARM); Serial.println("SCHARF (Handy-Seite)");
    return nullptr;
  }
  BEEP(BEEP_REFUSE);
  Serial.println("Freigabe abgelehnt: Gas loslassen / Fehler beheben");
  return "abgelehnt: Gas loslassen, Fehler beheben, nicht waehrend Kalibrieren oder Flashen";
}

static void handleArm()
{
  int req = server.hasArg("on") ? (int)server.arg("on").toInt() : -1;
  const char *err = setArmed(req);
  char b[220];
  snprintf(b, sizeof b, "{\"ok\":%s,\"armed\":%s,\"msg\":\"%s\"}", err ? "false" : "true", armed ? "true" : "false",
           err ? err : (armed ? "scharf" : "gesperrt"));
  sendJson(b);
}

static void handleStatus()
{
  uint32_t now = millis();
  const char *mode = flashActive ? "FLASHEN" : calibMode ? "KALIBRIEREN" : (st.mode == TH_FAULT ? "FEHLER" : (!armed ? "GESPERRT" : (st.mode == TH_RUN ? "BEREIT" : "GAS LOSLASSEN")));
  char b[1200];
  snprintf(b, sizeof b,
           "{\"mode\":\"%s\",\"armed\":%s,\"raw\":%u,\"gear\":%u,\"rev\":%s,\"out\":%d,\"pending\":%s,\"calib\":%s,"
           "\"t0\":{\"volt\":%.2f,\"amp\":%.2f,\"speed\":%.2f,\"odom\":%ld,\"age\":%lu},"
           "\"t1\":{\"volt\":%.2f,\"amp\":%.2f,\"speed\":%.2f,\"odom\":%ld,\"age\":%lu},"
           "\"wh\":{\"st\":\"%s\",\"imu\":%s,\"pitch\":%.1f,\"rate\":%.1f,\"limit\":%d},"
           "\"fl\":{\"st\":\"%s\",\"active\":%s,\"pct\":%d,\"board\":%d,\"msg\":\"%s\"},\"settings\":",
           mode, armed ? "true" : "false", raw, gear + 1, rev ? "true" : "false", cmd, pendingApply ? "true" : "false", calibMode ? "true" : "false",
           tele[0].volt, tele[0].amp, tele[0].speed, (long)tele[0].odom, (unsigned long)(tele[0].ms ? now - tele[0].ms : 999999),
           tele[1].volt, tele[1].amp, tele[1].speed, (long)tele[1].odom, (unsigned long)(tele[1].ms ? now - tele[1].ms : 999999),
           wheelie_status_text(wst.status), (wst.have && wst.bad_ms == 0) ? "true" : "false",
           wst.have ? wst.pitch : 0.0f, wst.have ? wst.rate : 0.0f, (int)wst.limit,
           flash_state_text(fjob.state), flashActive ? "true" : "false", flash_job_percent(&fjob), flashBoard, fjob.msg);
  sendJson(String(b) + settingsJson() + "}");
}

static long argL(const char *n, long def) { return server.hasArg(n) ? server.arg(n).toInt() : def; }

static void handleSettings()
{
  Settings t = S;
  // erst als long begrenzen, damit negative/zu grosse Eingaben nicht beim Umwandeln umspringen
  t.gear[0]  = clampU(argL("gear1", t.gear[0]), 0, 65535);
  t.gear[1]  = clampU(argL("gear2", t.gear[1]), 0, 65535);
  t.gear[2]  = clampU(argL("gear3", t.gear[2]), 0, 65535);
  t.reverse  = clampU(argL("reverse", t.reverse), 0, 65535);
  t.rampUp   = clampU(argL("rampUp", t.rampUp), 0, 65535);
  t.rampDown = clampU(argL("rampDown", t.rampDown), 0, 65535);
  t.deadzone = clampU(argL("deadzone", t.deadzone), 0, 65535);
  t.invLeft  = argL("invLeft", t.invLeft) ? 1 : 0;
  t.invRight = argL("invRight", t.invRight) ? 1 : 0;
  t.whOn      = argL("whOn", t.whOn) ? 1 : 0;
  t.whAxis    = (uint8_t)clampU(argL("whAxis", t.whAxis), 0, 3);
  t.whStart   = clampU(argL("whStart", t.whStart), 0, 65535);
  t.whFull    = clampU(argL("whFull", t.whFull), 0, 65535);
  t.whRecover = clampU(argL("whRecover", t.whRecover), 0, 65535);
  t.whMode    = argL("whMode", t.whMode) ? 1 : 0;
  t.whTarget  = clampU(argL("whTarget", t.whTarget), 0, 65535);
  t.whKp      = clampU(argL("whKp", t.whKp), 0, 65535);
  t.whKi      = clampU(argL("whKi", t.whKi), 0, 65535);
  t.whKd      = clampU(argL("whKd", t.whKd), 0, 65535);
  t.whBrake   = clampU(argL("whBrake", t.whBrake), 0, 65535);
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
  uint8_t axis = S.whAxis;                 // Einbaulage des Sensors bleibt
  int16_t off = S.whOffset;
  defaultSettings(S);
  memcpy(S.wifiPass, keep, sizeof keep);
  S.whAxis = axis; S.whOffset = off;
  saveSettings();
  pendingApply = true;
  sendJson("{\"ok\":true,\"msg\":\"Werkseinstellungen gespeichert\"}");
}

static bool standstill();

static void handleLevel()
{
  if (out != 0 || !standstill()) { sendJson("{\"ok\":false,\"msg\":\"nur im Stillstand (Gas los, Raeder stehen)\"}"); return; }
  float off;
  if (!wheelie_set_level(&wst, &off)) { sendJson("{\"ok\":false,\"msg\":\"kein Sensor oder Fahrzeug bewegt sich\"}"); return; }
  S.whOffset = (int16_t)lroundf(off * 100.0f);
  sanitize(S);
  wheelie_set_offset(&wst, S.whOffset / 100.0f);
  saveSettings();
  sendJson("{\"ok\":true,\"msg\":\"waagerecht gespeichert\"}");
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
  server.on("/api/level", HTTP_POST, handleLevel);
  server.on("/api/arm", HTTP_POST, handleArm);
  server.on("/api/flash", HTTP_POST, handleFlashStart, handleFlashUpload);
  server.on("/api/flashprobe", HTTP_POST, handleFlashProbe);
  server.onNotFound([]() { server.send(404, "text/plain", "nicht gefunden"); });
  server.begin();
  Serial.printf("WLAN \"%s\" aktiv, Passwort: %s%s, Seite: http://%s\n", WIFI_SSID, apPass,
                S.wifiPass[0] ? " (eigenes)" : " (Start-Passwort)", WiFi.softAPIP().toString().c_str());
}

static uint16_t speedNow()
{
  uint32_t now = millis();
  if (now - tele[0].ms < 500) return (uint16_t)(fabsf(tele[0].speed) * 100.0f);
  return 0;
}

static bool standstill() { return speedNow() <= cfg.shift_speed_max; }

// ---------------- Hauptprogramm ----------------
void setup()
{
  Serial.begin(115200);
  Serial2.begin(BUS_BAUD, SERIAL_8N1, PIN_BUS_RX, PIN_BUS_TX);
  pinMode(PIN_REVERSE, INPUT_PULLUP);
  pinMode(PIN_GEAR_LOW, INPUT_PULLUP);
  pinMode(PIN_GEAR_HIGH, INPUT_PULLUP);
  buzzerInit();
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_THROTTLE, ADC_11db);   // Messbereich bis ca. 3,1 V
  loadSettings();
  settingsToConfig(cfg);
  throttle_init(&st, &cfg);
  settingsToWheelie(wcfg);
  wheelie_init(&wst, &wcfg);
  wheelie_set_offset(&wst, S.whOffset / 100.0f);
  Wire.begin(PIN_IMU_SDA, PIN_IMU_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(5);                    // ms - ein haengender Sensor darf die Regelschleife nicht aufhalten
  imuFound = imuBegin();
  Serial.printf("Lagesensor MPU-6050: %s, Wheelie-Kontrolle %s\n", imuFound ? "gefunden" : "nicht gefunden",
                S.whOn ? "EIN" : "aus");
  setupWeb();
  BEEP(BEEP_BOOT);
  Serial.println("esp32-controller gestartet: Motoren GESPERRT. Gas loslassen, dann auf der Handy-Seite Scharf schalten");
}

void loop()
{
  static uint32_t tLast = 0, tDebug = 0;
  static uint8_t sendCount = 0;

  server.handleClient();
  readReplies();

  uint32_t now = millis();
  beepTick(now);
  if (now - tLast < LOOP_MS) return;
  uint16_t dt = (uint16_t)(now - tLast);
  if (dt > 200) dt = 200;
  tLast = now;

  raw = readThrottleRaw();
  rev = digitalRead(PIN_REVERSE) == LOW;
  gear = readGear();

  uint16_t speedAbs = speedNow();

  // neue Einstellungen nur im Stillstand uebernehmen (Ausgang 0, Rad steht)
  if (pendingApply && out == 0 && cmd == 0 && speedAbs <= cfg.shift_speed_max) {
    settingsToConfig(cfg);          // st.cfg zeigt auf cfg, Zustand bleibt erhalten
    settingsToWheelie(wcfg);        // wst.cfg zeigt auf wcfg
    pendingApply = false;
    Serial.println("Einstellungen uebernommen");
  }

  if (calibMode) {
    out = 0;
    throttle_init(&st, &cfg);       // nach dem Kalibrieren wieder normal mit Leerlauf-Freigabe starten
  } else {
    out = throttle_update(&st, raw, rev, gear, speedAbs, dt);   // -1000..1000
    if (COAST_ON_RELEASE && st.mode == TH_RUN && st.target_fp == 0) {
      st.out_fp = 0; out = 0;       // Gas losgelassen: keine Rampe nach unten, sofort Freilauf; Anfahren startet wieder bei 0
    }
  }

  // Wheelie-Kontrolle: Sensor lesen (bei Ausfall alle 1 s neu suchen) und Sollwert begrenzen
  wheelie_imu_t imu;
  bool imuOk = false;
  if (imuFound) {
    imuOk = imuRead(imu);
    if (!imuOk) imuFound = false;
  } else if (now - imuRetryMs >= 1000) {
    imuRetryMs = now;
    imuFound = imuBegin();
  }
  updateWheelAcc(now);
  out = wheelie_update(&wst, imuOk ? &imu : NULL, out, out == 0 && speedAbs <= cfg.shift_speed_max, wheelAccG, dt);

  // Platine flashen: solange es laeuft, bekommen beide Motoren 0, danach ist wieder gesperrt (Handy-Seite) und die Gas-Freigabe wie nach dem Start
  if (flashService()) {
    out = 0; cmd = 0; armed = false;
    throttle_init(&st, &cfg);
  } else {
    // Fehler (Gaskabel ab o. ae.) oder Kalibrieren: sofort gesperrt, neu freigeben auf der Handy-Seite
    if (armed && (calibMode || st.mode == TH_FAULT)) {
      armed = false; BEEP(BEEP_REFUSE); Serial.println("GESPERRT (Fehler/Kalibrieren)");
    }

    if (armed) {
      cmd = out;
    } else if (calibMode || st.mode == TH_FAULT) {
      cmd = 0;                      // Gaskabel ab / Fehler: sofort 0, keine Rampe
    } else if (cmd != 0 && COAST_ON_RELEASE) {
      cmd = 0;                      // gesperrt: sofort Freilauf, keine Bremsrampe
    } else if (cmd != 0) {          // gesperrt: weich auf 0 mit der eingestellten Bremsrampe
      int step = (int)(1000L * dt / max((int)S.rampDown, 1));
      if (step < 1) step = 1;
      cmd = (cmd > 0) ? (int16_t)max(0, cmd - step) : (int16_t)min(0, cmd + step);
    }
  }

  if (++sendCount >= SEND_EVERY) {
    sendCount = 0;
    uint8_t ws = WSTATE_NORMAL | ((COAST_ON_RELEASE && cmd == 0) ? WSTATE_DISABLE : 0);
    sendSpeed(SLAVE_LEFT,  S.invLeft  ? -cmd : cmd, ws);
    sendSpeed(SLAVE_RIGHT, S.invRight ? -cmd : cmd, ws);
  }

  if (now - tDebug >= DEBUG_EVERY_MS) {
    tDebug = now;
    const char *mode = flashActive ? "FLASH" : calibMode ? "KALIB" : (st.mode == TH_RUN ? "RUN" : (st.mode == TH_FAULT ? "FEHLER" : "WARTE"));
    Serial.printf("%s%s gas_adc=%u stufe=%u rueck=%d soll=%d | #0 %.1fV %.2fA v=%.2f%s | wheelie %s %.1f Grad\n",
                  armed ? "" : "GESPERRT ", mode, raw, gear + 1, rev, cmd,
                  tele[0].volt, tele[0].amp, tele[0].speed,
                  (now - tele[0].ms < 1000) ? "" : " (keine Antwort)",
                  wheelie_status_text(wst.status), wst.have ? wst.pitch : 0.0f);
  }
}
