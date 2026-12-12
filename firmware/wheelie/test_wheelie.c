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

/* Physik-Modell eines Fahrzeugs mit Antrieb hinten (Pendel um die Hinterachse):
 *   Neigung'' = A * Leistung - B * sin(Kipppunkt - Neigung) - D * Neigung'
 * Front auf dem Boden: Neigung >= 0. Mit A=500, B=300, Kipppunkt 40 Grad hebt die Front ab ca. 39 %
 * Leistung ab, 15 Grad halten braucht ca. 25 %. Kreisel bekommt etwas Rauschen. */
static float ph_rate = 0.0f;
static int16_t min_out, max_over;   /* kleinster Ausgang, groesste Ueberschreitung des Gases */
static float ph_min, ph_max, ph_sum; static int ph_n;
static unsigned rnd = 12345;
static float noise(void) { rnd = rnd * 1103515245u + 12345u; return ((rnd >> 16) % 1000) / 1000.0f - 0.5f; }

static void phys(int16_t cmd, int ms)
{
    for (int t = 0; t < ms; t += 20) {
        wheelie_imu_t m = imu_at(pitch_now, ph_rate + noise() * 2.0f, 0);
        m.ax += noise() * 0.02f;
        last = wheelie_update(&st, &m, cmd, false, 0, 20);
        if (last < min_out) min_out = last;
        if (cmd >= 0 && last - cmd > max_over) max_over = (int16_t)(last - cmd);
        float acc = 500.0f * last / 1000.0f - 300.0f * sinf((40.0f - pitch_now) / 57.29578f) - 2.0f * ph_rate;
        ph_rate += acc * 0.02f;
        pitch_now += ph_rate * 0.02f;
        if (pitch_now <= 0.0f) { pitch_now = 0.0f; if (ph_rate < 0) ph_rate = 0; }
        if (pitch_now >= 90.0f) { pitch_now = 90.0f; if (ph_rate > 0) ph_rate = 0; }   /* liegt auf dem Ruecken */
        if (t >= ms / 2) { if (pitch_now < ph_min) ph_min = pitch_now; if (pitch_now > ph_max) ph_max = pitch_now; ph_sum += pitch_now; ph_n++; }
    }
}

static void hold_fresh(float target)
{
    fresh(true);
    cfg.mode = WH_MODE_HOLD;
    cfg.target_deg = target;
    ph_rate = 0; min_out = 0; max_over = 0;
    run(0, 0, 500, true, 0, 0);
}

static void stats_reset(void) { ph_min = 999; ph_max = -999; ph_sum = 0; ph_n = 0; }

static void holdtests(void)
{
    char msg[120];
    static const float targets[] = {15.0f, 25.0f, 35.0f};

    for (int i = 0; i < 3; i++) {
        float tg = targets[i];
        hold_fresh(tg);
        phys(1000, 1000);
        stats_reset();
        phys(1000, 6000);
        snprintf(msg, sizeof msg, "Halten %.0f Grad, Vollgas: Front bleibt bei %.0f +-2 Grad (%.1f..%.1f)", tg, tg, ph_min, ph_max);
        CHECK(ph_min > tg - 2.0f && ph_max < tg + 2.0f && st.status == WH_HOLDING, msg);
    }
    CHECK(max_over == 0, "Halten: Ausgang nie hoeher als das Gas");
    CHECK(min_out >= 0, "Halten ohne Bremse: Ausgang nie negativ");

    hold_fresh(15.0f);
    phys(500, 1000);
    stats_reset();
    phys(500, 6000);
    CHECK(ph_min > 13.0f && ph_max < 17.0f, "Halten mit halbem Gas: Front bleibt bei 15 Grad");

    hold_fresh(15.0f);
    stats_reset();
    phys(300, 4000);
    CHECK(ph_max < 2.0f && max_over == 0, "zu wenig Gas (30 %): Front kommt nicht hoch, Gas bleibt Obergrenze");

    hold_fresh(15.0f);
    phys(1000, 4000);
    phys(0, 2500);
    CHECK(pitch_now == 0.0f && last == 0 && st.status == WH_READY, "Gas los: Front kommt runter, Ausgang 0");

    hold_fresh(15.0f);
    phys(1000, 4000);
    ph_rate += 60.0f;                                /* Stoss: Front schnellt hoch */
    stats_reset();
    phys(1000, 4000);
    CHECK(st.status == WH_HOLDING && ph_max < 15.0f + WH_HOLD_PROT_FULL && fabsf(pitch_now - 15.0f) < 2.0f,
          "Stoss nach oben (60 Grad/s): faengt sich, kein Ueberschlag");

    /* Ueberschlag-Schutz */
    hold_fresh(15.0f);
    run(1000, 31.0f, 1000, false, 0, 0);            /* von Hand auf 31 Grad gedrueckt */
    run(1000, 0, 500, false, 0, 0);
    CHECK(last == 0, "Halten: Front 16 Grad ueber Ziel -> Schutz, vorwaerts 0");

    /* Kippwinkel richtet sich nach dem Ziel */
    hold_fresh(55.0f);
    run(0, 70.0f, 1000, false, 0, 0);
    run(0, 0, 500, false, 0, 0);
    CHECK(st.status != WH_TIPPED, "Ziel 55 Grad: 70 Grad gilt noch nicht als umgekippt");
    run(0, 16.0f, 1000, false, 0, 0);
    run(0, 0, 500, false, 0, 0);
    CHECK(st.status == WH_TIPPED, "Ziel 55 Grad: ueber 80 Grad umgekippt");

    /* nahe am Kipppunkt (Modell: 40 Grad) ohne Bremse nicht zu halten - mit Bremse schon */
    hold_fresh(38.0f);
    phys(1000, 6000);
    CHECK(st.status == WH_TIPPED, "Ziel 38 Grad (Kipppunkt 40) ohne Bremse: ueberschlaegt sich -> Motoren 0");
    hold_fresh(38.0f);
    cfg.brake_permille = 300;
    phys(1000, 1000);
    stats_reset();
    phys(1000, 6000);
    CHECK(ph_min > 36.0f && ph_max < 40.0f, "Ziel 38 Grad mit Bremse 30 %: wird gehalten");

    /* Bremse */
    hold_fresh(15.0f);
    cfg.brake_permille = 300;
    phys(1000, 4000);
    ph_rate += 60.0f;
    phys(1000, 3000);
    CHECK(min_out < 0 && min_out >= -300 && fabsf(pitch_now - 15.0f) < 2.0f, "mit Bremse 30 %: bremst beim Ueberziehen, hoechstens 30 %");

    /* Modus Verhindern mit demselben (sehr kraeftigen) Modell und Dauer-Vollgas: Front bleibt unter
     * "Leistung 0 bei" und kommt immer wieder runter (kein Dauer-Wheelie) */
    fresh(true);
    ph_rate = 0;
    stats_reset();
    phys(1000, 4000);
    snprintf(msg, sizeof msg, "Verhindern, Dauer-Vollgas: Spitze %.1f < 12 Grad, Mittel %.1f < 5 Grad, setzt auf (min %.1f)",
             ph_max, ph_sum / ph_n, ph_min);
    CHECK(ph_max < 12.0f && ph_sum / ph_n < 5.0f && ph_min < 0.5f, msg);

    /* rueckwaerts im Modus Halten unveraendert */
    hold_fresh(15.0f);
    run(-500, 0, 500, false, 0, 0);
    CHECK(last == -500, "Halten: rueckwaerts unveraendert");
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

    /* ================= Modus Halten (mit einfachem Physik-Modell) ================= */
    holdtests();

    printf("%s\n", fails ? "FEHLGESCHLAGEN" : "ALLE TESTS BESTANDEN");
    return fails;
}
