#include "wheelie.h"
#include <math.h>
#include <string.h>

#define RAD2DEG 57.29578f

void wheelie_default_config(wheelie_config_t *c)
{
    c->enabled           = false;   /* erst einschalten, wenn der Sensor verbaut und kalibriert ist */
    c->axis              = WH_AXIS_PX;
    c->start_deg         = 4.0f;    /* Front ca. 3-4 cm hoch bei ca. 50 cm Radstand */
    c->full_deg          = 12.0f;
    c->tip_deg           = 45.0f;
    c->lookahead_s       = 0.15f;
    c->recover_ms        = 800;
    c->filter_tau_s      = 2.5f;
    c->imu_timeout_ms    = 200;
    c->imu_lost_permille = 400;
    c->mode              = WH_MODE_PREVENT;
    c->target_deg        = 15.0f;
    c->kp                = 60.0f;
    c->ki                = 60.0f;
    c->kd                = 12.0f;
    c->brake_permille    = 0;
}

void wheelie_init(wheelie_state_t *s, const wheelie_config_t *c)
{
    memset(s, 0, sizeof *s);
    s->cfg   = c;
    s->limit = 1000.0f;
    s->status = c->enabled ? WH_NO_IMU : WH_OFF;
}

void wheelie_set_offset(wheelie_state_t *s, float offset)
{
    s->offset = offset;
    s->pitch  = s->angle - offset;
}

bool wheelie_set_level(wheelie_state_t *s, float *offset_out)
{
    if (!s->have || s->bad_ms > 0 || fabsf(s->rate) > 3.0f) return false;
    wheelie_set_offset(s, s->angle);
    if (offset_out) *offset_out = s->offset;
    return true;
}

const char *wheelie_status_text(wheelie_status_t st)
{
    switch (st) {
    case WH_OFF:      return "AUS";
    case WH_NO_IMU:   return "KEIN SENSOR";
    case WH_READY:    return "BEREIT";
    case WH_ACTIVE:   return "GREIFT";
    case WH_TIPPED:   return "UMGEKIPPT";
    case WH_IMU_LOST: return "SENSOR WEG";
    case WH_HOLDING:  return "HAELT";
    }
    return "?";
}

/* Sensor-Achsen -> Fahrtrichtung (f) und Drehrate um die Querachse (+ = Front hebt). */
static void map_axes(uint8_t axis, const wheelie_imu_t *m, float *f, float *rate)
{
    switch (axis) {
    default:
    case WH_AXIS_PX: *f =  m->ax; *rate = -m->gy; break;
    case WH_AXIS_NX: *f = -m->ax; *rate =  m->gy; break;
    case WH_AXIS_PY: *f =  m->ay; *rate =  m->gx; break;
    case WH_AXIS_NY: *f = -m->ay; *rate = -m->gx; break;
    }
}

static void measure(wheelie_state_t *s, const wheelie_imu_t *m, bool standstill, float wheel_acc_g, float dt)
{
    const wheelie_config_t *c = s->cfg;
    float f, rate_raw, acc_angle, a;

    map_axes(c->axis, m, &f, &rate_raw);

    /* Kreisel-Drift im Stillstand nachlernen (Zeitkonstante ca. 1 s), nur wenn sich nichts dreht. */
    if (standstill && fabsf(rate_raw - s->gyro_bias) < 5.0f) {
        float k = dt / 1.0f;
        if (k > 1.0f) k = 1.0f;
        s->gyro_bias += (rate_raw - s->gyro_bias) * k;
    }
    s->rate = rate_raw - s->gyro_bias;

    /* Winkel aus der Schwerkraft; Beschleunigung aus der Raddrehzahl abziehen. */
    acc_angle = atan2f(f - wheel_acc_g, m->az) * RAD2DEG;

    if (!s->have) {
        s->angle = acc_angle;
        s->have  = true;
    } else {
        a = c->filter_tau_s / (c->filter_tau_s + dt);
        s->angle = a * (s->angle + s->rate * dt) + (1.0f - a) * acc_angle;
    }
    s->pitch = s->angle - s->offset;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* Begrenzung aus der Neigung (plus Vorhersage) zwischen start und full, mit langsamer Freigabe. */
static void update_limit(wheelie_state_t *s, float start, float full, float recover_step)
{
    float pred = s->pitch + (s->rate > 0.0f ? s->rate * s->cfg->lookahead_s : 0.0f);
    float target;
    if (pred <= start)                     target = 1000.0f;
    else if (pred >= full || full <= start) target = 0.0f;
    else                                   target = 1000.0f * (full - pred) / (full - start);

    if (s->pitch > start) {
        /* Front ist ueber der Schwelle: Begrenzung nicht nur halten, sondern weiter senken, bis die
         * Front wieder unten ist (sonst pendelt sich ein kleiner Dauer-Wheelie zwischen start und full ein). */
        float down = s->limit - recover_step;
        if (down < 0.0f) down = 0.0f;
        if (down < target) target = down;
    }
    if (target < s->limit) {
        s->limit = target;                             /* sofort runter */
    } else {
        s->limit += recover_step;                      /* langsam wieder frei */
        if (s->limit > target) s->limit = target;
    }
}

static int16_t finish(wheelie_state_t *s, int16_t out) { s->last_out = out; return out; }

int16_t wheelie_update(wheelie_state_t *s, const wheelie_imu_t *imu, int16_t cmd,
                       bool standstill, float wheel_acc_g, uint16_t dt_ms)
{
    const wheelie_config_t *c = s->cfg;
    float dt = dt_ms / 1000.0f;
    float recover_step, tip;
    bool  valid = false;
    bool  hold = c->mode == WH_MODE_HOLD;

    if (imu) {
        valid = isfinite(imu->ax) && isfinite(imu->ay) && isfinite(imu->az) &&
                isfinite(imu->gx) && isfinite(imu->gy) && isfinite(imu->gz) &&
                (fabsf(imu->ax) + fabsf(imu->ay) + fabsf(imu->az)) > 0.2f;   /* alles 0 = Sensor tot */
    }
    if (valid) {
        measure(s, imu, standstill, wheel_acc_g, dt);
        s->bad_ms = 0;
    } else if (s->bad_ms < 600000u) {
        s->bad_ms += dt_ms;
    }

    if (!c->enabled) {
        s->status  = WH_OFF;
        s->limit   = 1000.0f;
        s->tipped  = false;
        s->holding = false;
        return finish(s, cmd);
    }

    recover_step = c->recover_ms ? 1000.0f * dt_ms / c->recover_ms : 1000.0f;

    if (!s->have || s->bad_ms > c->imu_timeout_ms) {
        /* Sensor fehlt: in 1 s auf die Notbegrenzung herunter, nie hoch. */
        s->status  = s->have ? WH_IMU_LOST : WH_NO_IMU;
        s->tipped  = false;
        s->holding = false;
        if (s->limit > c->imu_lost_permille) {
            s->limit -= 1.0f * dt_ms;                      /* 1000 Promille pro Sekunde */
            if (s->limit < c->imu_lost_permille) s->limit = c->imu_lost_permille;
        } else if (s->limit < c->imu_lost_permille) {
            s->limit += recover_step;
            if (s->limit > c->imu_lost_permille) s->limit = c->imu_lost_permille;
        }
        return finish(s, (cmd > 0 && cmd > (int16_t)s->limit) ? (int16_t)s->limit : cmd);
    }

    /* Umgekippt: halten, bis das Fahrzeug wieder normal steht. */
    tip = hold ? fminf(WH_HOLD_TIP_MAX, c->target_deg + WH_HOLD_TIP_MARGIN) : c->tip_deg;
    if (fabsf(s->pitch) > tip) s->tipped = true;
    else if (s->tipped && fabsf(s->pitch) < c->start_deg) s->tipped = false;
    if (s->tipped) {
        s->status  = WH_TIPPED;
        s->limit   = 0.0f;
        s->holding = false;
        return finish(s, 0);
    }

    if (!hold) {
        update_limit(s, c->start_deg, c->full_deg, recover_step);
        s->holding = false;
        s->status = (s->limit < 999.0f) ? WH_ACTIVE : WH_READY;
        return finish(s, (cmd > 0 && cmd > (int16_t)s->limit) ? (int16_t)s->limit : cmd);
    }

    /* ---- Modus Halten ---- */
    update_limit(s, c->target_deg + WH_HOLD_PROT_START, c->target_deg + WH_HOLD_PROT_FULL, recover_step);

    if (cmd > 0 && s->pitch >= c->start_deg) {
        float e = c->target_deg - s->pitch;            /* + = Front zu tief -> mehr Leistung */
        float lo = -(float)c->brake_permille;
        if (lo < -32767.0f) lo = -32767.0f;   /* Typ-Grenze von int16 */
        float u;
        if (!s->holding) {
            s->holding = true;
            s->integ = 0.0f;                           /* Regler startet bei 0, P- und D-Anteil bremsen den Aufstieg */
        }
        if (fabsf(e) < 5.0f)                           /* nur nahe am Ziel nachfuehren (kein Aufladen beim Hochziehen) */
            s->integ = clampf(s->integ + c->ki * e * dt, lo, 1000.0f);
        u = clampf(s->integ + c->kp * e - c->kd * s->rate, lo, 1000.0f);
        if (u > cmd) u = cmd;                          /* Gas ist die Obergrenze */
        if (u > s->limit) u = s->limit;                /* Ueberschlag-Schutz */
        s->status = WH_HOLDING;
        return finish(s, (int16_t)lroundf(u));
    }

    s->holding = false;
    s->status = (s->limit < 999.0f) ? WH_ACTIVE : WH_READY;
    return finish(s, (cmd > 0 && cmd > (int16_t)s->limit) ? (int16_t)s->limit : cmd);
}
