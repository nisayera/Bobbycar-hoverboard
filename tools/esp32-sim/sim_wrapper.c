/* sim_wrapper.c - duenne Schicht um throttle.c und wheelie.c fuer den Python-Simulator (ctypes) */
#include "throttle.h"
#include "wheelie.h"
#include <math.h>

static throttle_config_t cfg;
static throttle_state_t st;

void sim_init(void)
{
    throttle_default_config(&cfg);
    throttle_init(&st, &cfg);
}

/* gleiche Umrechnung wie settingsToConfig() im ESP32-Sketch */
void sim_apply(int g1, int g2, int g3, int rev, int ramp_up, int ramp_down, int deadzone, int idle_raw, int full_raw)
{
    throttle_default_config(&cfg);
    cfg.gear_permille[0] = (uint16_t)g1;
    cfg.gear_permille[1] = (uint16_t)g2;
    cfg.gear_permille[2] = (uint16_t)g3;
    cfg.reverse_permille = (uint16_t)rev;
    cfg.ramp_up_ms = (uint16_t)ramp_up;
    cfg.ramp_down_ms = (uint16_t)ramp_down;
    cfg.deadzone_permille = (uint16_t)deadzone;
    cfg.adc_idle_nom = (uint16_t)idle_raw;
    cfg.adc_full = (uint16_t)full_raw;
    cfg.adc_fault_low = (uint16_t)(idle_raw * 6 / 10 > 100 ? idle_raw * 6 / 10 : 100);
    cfg.adc_fault_high = (uint16_t)(full_raw + 400 < 4000 ? full_raw + 400 : 4000);
}

void sim_restart(void) { throttle_init(&st, &cfg); }

int sim_update(int raw, int reverse, int gear, int speed_abs, int dt_ms)
{
    return throttle_update(&st, (uint16_t)raw, reverse != 0, (uint8_t)gear, (uint16_t)speed_abs, (uint16_t)dt_ms);
}

int sim_mode(void) { return (int)st.mode; }
int sim_shift_speed_max(void) { return cfg.shift_speed_max; }

/* ---- Wheelie-Kontrolle (gleiche Umrechnung wie settingsToWheelie() im Sketch) ---- */
static wheelie_config_t wcfg;
static wheelie_state_t wst;

void sim_wh_apply(int on, int axis, int start_d10, int full_d10, int recover_ms, int offset_d100, int restart,
                  int mode, int target_d10, int kp, int ki, int kd, int brake)
{
    wheelie_default_config(&wcfg);
    wcfg.enabled = on != 0;
    wcfg.axis = (uint8_t)axis;
    wcfg.start_deg = start_d10 / 10.0f;
    wcfg.full_deg = full_d10 / 10.0f;
    wcfg.recover_ms = (uint16_t)recover_ms;
    wcfg.mode = (uint8_t)mode;
    wcfg.target_deg = target_d10 / 10.0f;
    wcfg.kp = (float)kp; wcfg.ki = (float)ki; wcfg.kd = (float)kd;
    wcfg.brake_permille = (uint16_t)brake;
    if (wcfg.mode == WH_MODE_HOLD && wcfg.start_deg > wcfg.target_deg - 2.0f) wcfg.start_deg = wcfg.target_deg - 2.0f;
    if (restart) wheelie_init(&wst, &wcfg);
    wheelie_set_offset(&wst, offset_d100 / 100.0f);
}

/* pitch_d10 = simulierte Neigung in Zehntel Grad (Sensor flach, +X nach vorn), rate in Zehntel Grad/s;
 * imu = 0: Sensor abgezogen. */
int sim_wh_update(int cmd, int imu, int pitch_d10, int rate_d10, int standstill, int dt_ms)
{
    wheelie_imu_t m;
    float r = pitch_d10 / 10.0f / 57.29578f;
    m.ax = sinf(r); m.ay = 0; m.az = cosf(r);
    m.gx = 0; m.gy = -rate_d10 / 10.0f; m.gz = 0;
    return wheelie_update(&wst, imu ? &m : 0, (int16_t)cmd, standstill != 0, 0.0f, (uint16_t)dt_ms);
}

int sim_wh_level(void)
{
    float off;
    return wheelie_set_level(&wst, &off) ? (int)lroundf(off * 100.0f) : -99999;
}

int sim_wh_status(void) { return (int)wst.status; }
int sim_wh_imu(void) { return wst.have && wst.bad_ms == 0; }
int sim_wh_pitch_d10(void) { return (int)lroundf(wst.pitch * 10.0f); }
int sim_wh_limit(void) { return (int)wst.limit; }
