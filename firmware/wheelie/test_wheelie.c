/* test_wheelie.c - PC-Tests fuer die Wheelie-Kontrolle (wheelie.c) */
#include "wheelie.h"
#include <math.h>
#include <stdio.h>

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s (Zeile %d)\n", msg, __LINE__); fails++; } else { printf("ok:   %s\n", msg); } } while (0)

static wheelie_config_t cfg;
static wheelie_state_t st;
static int16_t last;
static float pitch_now = 0.0f;   /* "echte" Neigung des Fahrzeugs in Grad */
static float mount = 0.0f;       /* Sensor schief eingebaut (Grad)        */
static float bias = 0.0f;        /* Kreisel-Drift (Grad/s)                */

/* Messwerte eines flach eingebauten Sensors, +X nach vorn */
static wheelie_imu_t imu_at(float deg, float rate_dps, float fwd_acc_g)
{
    wheelie_imu_t m;
    float r = (deg + mount) / 57.29578f;
    m.ax = sinf(r) + fwd_acc_g * cosf(r);
    m.ay = 0.0f;
    m.az = cosf(r) - fwd_acc_g * sinf(r);
    m.gx = 0.0f;
    m.gy = -rate_dps + bias;   /* Front hebt = Drehung um -Y */
    m.gz = 0.0f;
    return m;
}

/* faehrt ms Millisekunden in 20-ms-Schritten, Neigung aendert sich mit rate Grad/s */
static void run(int16_t cmd, float rate, int ms, bool still, float acc_g, float wheel_acc_g)
{
    for (int t = 0; t < ms; t += 20) {
        pitch_now += rate * 0.02f;
        wheelie_imu_t m = imu_at(pitch_now, rate, acc_g);
        last = wheelie_update(&st, &m, cmd, still, wheel_acc_g, 20);
    }
}

static void run_noimu(int16_t cmd, int ms)
{
    for (int t = 0; t < ms; t += 20) last = wheelie_update(&st, NULL, cmd, false, 0.0f, 20);
}

static void fresh(bool on)
{
    wheelie_default_config(&cfg);
    cfg.enabled = on;
    wheelie_init(&st, &cfg);
    pitch_now = 0.0f; mount = 0.0f; bias = 0.0f;
}

int main(void)
{
    /* 1. Aus: reicht alles durch, auch ohne Sensor */
    fresh(false);
    run_noimu(1000, 500);
    CHECK(last == 1000 && st.status == WH_OFF, "aus: Sollwert unveraendert, auch ohne Sensor");

    /* 2. Ebene Fahrt: keine Begrenzung */
    fresh(true);
    run(1000, 0, 1000, false, 0, 0);
    CHECK(last == 1000 && st.status == WH_READY, "eben: volle Leistung, Status BEREIT");

    /* 3. Front hebt sich: Begrenzung greift und erreicht 0 */
    fresh(true);
    run(1000, 0, 500, false, 0, 0);
    run(1000, 20, 300, false, 0, 0);          /* auf 6 Grad */
    CHECK(last < 1000 && st.status == WH_ACTIVE, "Front 6 Grad + steigend: Leistung reduziert");
    int16_t at6 = last;
    run(1000, 20, 400, false, 0, 0);          /* auf 14 Grad */
    CHECK(last == 0, "Front 14 Grad: vorwaerts 0");
    CHECK(at6 < 700, "Vorhersage aus Drehrate greift frueh (bei 6 Grad unter 70 %)");

    /* 4. Front wieder unten: langsame Freigabe, kein Sprung */
    run(1000, -40, 350, false, 0, 0);         /* zurueck auf 0 */
    pitch_now = 0.0f;
    run(1000, 0, 100, false, 0, 0);
    CHECK(last < 800, "nach dem Aufsetzen: nicht sofort volle Leistung");
    run(1000, 0, 1000, false, 0, 0);
    CHECK(last == 1000 && st.status == WH_READY, "nach ca. 0,8 s wieder volle Leistung");

    /* 5. Rueckwaerts und Bremsen werden nicht begrenzt */
    fresh(true);
    pitch_now = 10.0f;
    run(-500, 0, 2000, false, 0, 0);
    CHECK(last == -500, "rueckwaerts bei angehobener Front: unveraendert");

    /* 6. Umgekippt: beide Richtungen 0, bis es wieder steht */
    fresh(true);
    pitch_now = 80.0f;
    run(1000, 0, 2000, false, 0, 0);
    CHECK(last == 0 && st.status == WH_TIPPED, "umgekippt (80 Grad): 0");
    run(-500, 0, 200, false, 0, 0);
    CHECK(last == 0, "umgekippt: auch rueckwaerts 0");
    run(500, -60, 1000, false, 0, 0);         /* aufrichten auf 20 Grad (Kreisel misst mit) */
    run(500, 0, 2000, false, 0, 0);
    CHECK(st.status == WH_TIPPED, "halb aufgerichtet (20 Grad): bleibt gesperrt");
    run(500, -20, 1000, false, 0, 0);         /* zurueck auf die Raeder */
    run(500, 0, 1500, false, 0, 0);
    CHECK(last == 500 && st.status == WH_READY, "wieder auf den Raedern: freigegeben");

    /* 7. Sensor schief eingebaut: Nullpunkt setzen */
    fresh(true);
    mount = 7.0f;
    run(1000, 0, 6000, true, 0, 0);
    CHECK(last < 1000, "Sensor 7 Grad schief, ohne Nullpunkt: begrenzt");
    float off = 0;
    CHECK(wheelie_set_level(&st, &off) && fabsf(off - 7.0f) < 0.3f, "Waagerecht setzen: Nullpunkt ca. 7 Grad");
    run(1000, 0, 1500, true, 0, 0);
    CHECK(last == 1000, "nach Nullpunkt: volle Leistung");

    /* 8. Kreisel-Drift wird im Stillstand gelernt */
    fresh(true);
    bias = 3.0f;
    run(0, 0, 4000, true, 0, 0);
    CHECK(fabsf(st.gyro_bias - (-3.0f)) < 0.3f, "Kreisel-Drift 3 Grad/s im Stillstand gelernt");
    run(1000, 0, 5000, false, 0, 0);
    CHECK(last == 1000 && fabsf(st.pitch) < 1.0f, "mit Drift: Winkel bleibt bei 0, volle Leistung");

    /* 9. Starkes Anfahren (0,3 g) ohne Front-hoch: mit Rad-Beschleunigung kein Fehlalarm */
    fresh(true);
    run(1000, 0, 500, false, 0, 0);
    run(1000, 0, 2000, false, 0.3f, 0.3f);
    CHECK(last == 1000, "Anfahren mit 0,3 g + Rad-Beschleunigung: keine Begrenzung");
    fresh(true);
    run(1000, 0, 500, false, 0, 0);
    run(1000, 0, 600, false, 0.25f, 0.0f);
    CHECK(last == 1000, "Anfahren 0,6 s mit 0,25 g ohne Rad-Daten: Filter verhindert Fehlalarm");

    /* 10. Sensor fehlt beim Start */
    fresh(true);
    run_noimu(1000, 2000);
    CHECK(last == 400 && st.status == WH_NO_IMU, "eingeschaltet ohne Sensor: auf 40 % begrenzt");

    /* 11. Sensor faellt waehrend der Fahrt aus: sanft auf 40 % */
    fresh(true);
    run(1000, 0, 500, false, 0, 0);
    run_noimu(1000, 200);
    CHECK(last == 1000, "Sensor 200 ms weg: noch keine Reaktion");
    run_noimu(1000, 300);
    CHECK(last > 400 && last < 1000, "Sensor weg: Leistung sinkt mit Rampe (kein Ruck)");
    run_noimu(1000, 1000);
    CHECK(last == 400 && st.status == WH_IMU_LOST, "Sensor weg: 40 %, Status SENSOR WEG");
    run(1000, 0, 100, false, 0, 0);
    run(1000, 0, 1000, false, 0, 0);
    CHECK(last == 1000 && st.status == WH_READY, "Sensor wieder da: Freigabe mit Rampe");

    /* 12. Sensor liefert nur Nullen (tot) oder NaN: gilt als ausgefallen */
    fresh(true);
    run(1000, 0, 500, false, 0, 0);
    for (int t = 0; t < 2000; t += 20) {
        wheelie_imu_t z = {0, 0, 0, 0, 0, 0};
        last = wheelie_update(&st, &z, 1000, false, 0, 20);
    }
    CHECK(last == 400 && st.status == WH_IMU_LOST, "Sensor liefert nur Nullen: ausgefallen");
    for (int t = 0; t < 2000; t += 20) {
        wheelie_imu_t n = {NAN, 0, 1, 0, 0, 0};
        last = wheelie_update(&st, &n, 1000, false, 0, 20);
    }
    CHECK(last == 400 && !isnan(st.pitch), "NaN vom Sensor: ignoriert, Winkel bleibt gueltig");

    /* 13. Waagerecht setzen nur in Ruhe */
    fresh(true);
    run(0, 0, 500, true, 0, 0);
    run(0, 30, 100, false, 0, 0);
    CHECK(!wheelie_set_level(&st, NULL), "Waagerecht setzen waehrend Drehung: abgelehnt");

    /* 14. andere Einbaurichtung: -Y nach vorn */
    fresh(true);
    cfg.axis = WH_AXIS_NY;
    for (int t = 0; t < 1500; t += 20) {
        float r = 14.0f / 57.29578f;
        wheelie_imu_t m = {0, -sinf(r), cosf(r), 0, 0, 0};
        last = wheelie_update(&st, &m, 1000, false, 0, 20);
    }
    CHECK(last == 0 && fabsf(st.pitch - 14.0f) < 0.5f, "Achse -Y nach vorn: 14 Grad erkannt, vorwaerts 0");

    printf("%s\n", fails ? "FEHLGESCHLAGEN" : "ALLE TESTS BESTANDEN");
    return fails;
}
