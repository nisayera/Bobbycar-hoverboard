#pragma once
// Attrappe fuer Wire (I2C) mit einem simulierten Lagesensor MPU-6050 auf Adresse 0x68
#include <stdint.h>
#include <math.h>
extern bool  g_imu_present;   // Sensor angeschlossen?
extern float g_imu_pitch;     // Neigung in Grad (+ = Front hoch), Sensor flach, +X nach vorn
extern float g_imu_rate;      // Drehrate in Grad/s (+ = Front hebt)
struct TwoWire {
  uint8_t reg = 0, buf[14]; int n = 0, pos = 0; bool txOk = false;
  void begin(int, int) {} void setClock(uint32_t) {} void setTimeOut(uint16_t) {}
  void beginTransmission(uint8_t a) { txOk = (a == 0x68) && g_imu_present; n = 0; }
  size_t write(uint8_t b) { if (n++ == 0) reg = b; return 1; }
  uint8_t endTransmission(bool = true) { return txOk ? 0 : 2; }
  static void put(uint8_t *p, float v) { long x = lroundf(v); if (x > 32767) x = 32767; if (x < -32768) x = -32768; p[0] = (uint8_t)((x >> 8) & 0xFF); p[1] = (uint8_t)(x & 0xFF); }
  uint8_t requestFrom(uint8_t a, uint8_t len) {
    if (a != 0x68 || !g_imu_present) return 0;
    pos = 0;
    if (reg == 0x75) { buf[0] = 0x68; return len; }
    float r = g_imu_pitch / 57.29578f;
    memset(buf, 0, sizeof buf);
    put(buf + 0, sinf(r) * 8192); put(buf + 4, cosf(r) * 8192);   // ax, az
    put(buf + 10, -g_imu_rate * 65.5f);                             // gy: Front hebt = Drehung um -Y
    return len;
  }
  int read() { return buf[pos++ % 14]; }
};
extern TwoWire Wire;
