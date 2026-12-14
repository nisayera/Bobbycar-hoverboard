#include "throttle.h"
#include <string.h>

void throttle_default_config(throttle_config_t *c)
{
    c->adc_fault_low      = 310;   /* ca. 0,25 V am Pin = 0,5 V am Gas */
    c->adc_fault_high     = 3000;  /* ca. 2,4 V am Pin = 4,8 V am Gas  */
    c->adc_idle_nom       = 518;   /* gemessen 0,835 V am Gas = 0,42 V am Pin */
    c->adc_full           = 2606;  /* 2,1 V am Pin = 4,2 V am Gas      */
    c->idle_window        = 250;
    c->deadzone_permille  = 50;
    c->filter_shift       = 3;
    c->ramp_up_ms         = 1500;
    c->ramp_down_ms       = 800;
    c->gear_permille[0]   = 500;
    c->gear_permille[1]   = 750;
    c->gear_permille[2]   = 1000;
    c->reverse_permille   = 500;
    c->shift_speed_max    = 5;
    c->init_ms            = 500;
    c->fault_clear_ms     = 1000;
    c->switch_debounce_ms = 50;
}

void throttle_init(throttle_state_t *s, const throttle_config_t *c)
{
    memset(s, 0, sizeof *s);
    s->cfg  = c;
    s->mode = TH_INIT;
}

static int32_t abs32(int32_t v) { return v < 0 ? -v : v; }

/* Gaswert 0..1000 Promille inkl. Totzone aus dem gefilterten ADC-Wert. */
static int32_t scale_throttle(const throttle_state_t *s, int32_t raw)
{
    const throttle_config_t *c = s->cfg;
    int32_t span = (int32_t)c->adc_full - (int32_t)s->idle;
    int32_t pos;
    int32_t dz = c->deadzone_permille;

    if (span < 100) span = 100;                 /* Schutz vor Division durch ~0 */
    span = span * 97 / 100;                     /* 3 % Reserve, damit 100 % sicher erreicht wird */
    pos = (raw - (int32_t)s->idle) * 1000 / span;
    if (pos < 0)    pos = 0;
    if (pos > 1000) pos = 1000;

    if (pos <= dz) return 0;
    return (pos - dz) * 1000 / (1000 - dz);
}

static void debounce(throttle_state_t *s, bool rev, uint8_t gear, uint16_t dt)
{
    const throttle_config_t *c = s->cfg;
    if (gear > 2) gear = 2;

    if (rev == s->rev_cand) {
        if (s->rev_ms < 60000u) s->rev_ms += dt;
    } else {
        s->rev_cand = rev;
        s->rev_ms = 0;
    }
    if (s->rev_ms >= c->switch_debounce_ms) s->rev_stable = s->rev_cand;

    if (gear == s->gear_cand) {
        if (s->gear_ms < 60000u) s->gear_ms += dt;
    } else {
        s->gear_cand = gear;
        s->gear_ms = 0;
    }
    if (s->gear_ms >= c->switch_debounce_ms) s->gear_stable = s->gear_cand;
}

int16_t throttle_update(throttle_state_t *s, uint16_t adc_raw, bool reverse_sw,
                        uint8_t gear_sw, uint16_t speed_abs, uint16_t dt_ms)
{
    const throttle_config_t *c = s->cfg;
    int32_t raw = adc_raw;
    int32_t filt, pos, limit, target_fp, step;
    bool signal_bad = (adc_raw < c->adc_fault_low) || (adc_raw > c->adc_fault_high);
    bool idle_ok;

    /* Gefilterter Wert (gleitender Mittelwert, Faktor 16 fuer Genauigkeit). */
    if (!s->have_sample) {
        s->filt16 = raw * 16;
        s->have_sample = true;
    } else {
        s->filt16 += ((raw * 16) - s->filt16) / (int32_t)(1u << c->filter_shift);
    }
    filt = s->filt16 / 16;

    /* Signal weg: SOFORT aus, ohne Rampe (Notabschaltung). */
    if (signal_bad) {
        s->mode  = (s->mode == TH_INIT) ? TH_INIT : TH_FAULT;
        s->ok_ms = 0;
        s->out_fp = 0;
        s->target_fp = 0;
        debounce(s, reverse_sw, gear_sw, dt_ms);
        return 0;
    }

    debounce(s, reverse_sw, gear_sw, dt_ms);

    if (s->mode != TH_RUN) {
        /* Start oder Wiederanlauf: Gas muss gueltig UND im Leerlauf sein. */
        idle_ok = abs32(filt - (int32_t)c->adc_idle_nom) <= (int32_t)c->idle_window;
        if (idle_ok) s->ok_ms += dt_ms; else s->ok_ms = 0;

        uint32_t need = (s->mode == TH_INIT) ? c->init_ms : c->fault_clear_ms;
        if (s->ok_ms >= need) {
            s->idle   = (uint16_t)filt;
            s->mode   = TH_RUN;
            s->out_fp = 0;
            s->dir_rev = s->rev_stable;   /* Schalterstellung beim Start uebernehmen */
        }
        s->out_fp = 0;
        s->target_fp = 0;
        return 0;
    }

    /* ---- Normalbetrieb ---- */
    pos = scale_throttle(s, filt);

    /* Richtung nur wechseln: Gas im Leerlauf, Ausgang 0, Fahrzeug (fast) steht. */
    if (s->rev_stable != s->dir_rev && pos == 0 && s->out_fp == 0 &&
        speed_abs <= c->shift_speed_max) {
        s->dir_rev = s->rev_stable;
    }

    /* Fahrstufe darf jederzeit wechseln, die Rampe macht es weich. */
    limit = c->gear_permille[s->gear_stable];
    if (s->dir_rev && (int32_t)c->reverse_permille < limit) limit = c->reverse_permille;

    target_fp = pos * limit;            /* Promille * 1000 */
    s->target_fp = target_fp;

    if (target_fp > s->out_fp) {
        if (c->ramp_up_ms == 0) {
            s->out_fp = target_fp;
        } else {
            step = (int32_t)(1000000UL * dt_ms / c->ramp_up_ms);
            s->out_fp += step;
            if (s->out_fp > target_fp) s->out_fp = target_fp;
        }
    } else if (target_fp < s->out_fp) {
        if (c->ramp_down_ms == 0) {
            s->out_fp = target_fp;
        } else {
            step = (int32_t)(1000000UL * dt_ms / c->ramp_down_ms);
            s->out_fp -= step;
            if (s->out_fp < target_fp) s->out_fp = target_fp;
        }
    }

    {
        int32_t out = s->out_fp / 1000;
        if (out > 32767) out = 32767;   /* Typ-Grenze: sonst wuerde die Richtung kippen; frei waehlbare Stufen duerfen darueber hinausgehen */
        return (int16_t)(s->dir_rev ? -out : out);
    }
}
