/* sim_wrapper.c - duenne Schicht um throttle.c fuer den Python-Simulator (ctypes) */
#include "throttle.h"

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
