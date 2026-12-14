#include "throttle.h"
#include <stdio.h>
#include <stdlib.h>

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s (Zeile %d)\n", msg, __LINE__); fails++; } else { printf("ok:   %s\n", msg); } } while (0)

#define IDLE  500    /* ADC bei losgelassenem Gas */
#define FULL  2606   /* ADC bei voll gedrehtem Gas */

static throttle_config_t cfg;
static throttle_state_t st;
static int16_t last;

/* laeuft ms Millisekunden in 10-ms-Schritten */
static void run(uint16_t adc, bool rev, uint8_t gear, uint16_t speed, int ms)
{
    for (int t = 0; t < ms; t += 10)
        last = throttle_update(&st, adc, rev, gear, speed, 10);
}

static void fresh(void)
{
    throttle_default_config(&cfg);
    throttle_init(&st, &cfg);
}

static void started(void)
{
    fresh();
    run(IDLE, false, 2, 0, 1000);   /* Start: Gas im Leerlauf */
}

int main(void)
{
    /* 1. Start im Leerlauf -> bleibt 0, geht in RUN */
    fresh();
    run(IDLE, false, 2, 0, 200);
    CHECK(last == 0 && st.mode == TH_INIT, "Start: in den ersten 200 ms noch gesperrt");
    run(IDLE, false, 2, 0, 600);
    CHECK(last == 0 && st.mode == TH_RUN, "Start: nach 800 ms freigegeben, Ausgang 0");

    /* 2. Start mit gedrueckt gehaltenem Gas -> bleibt gesperrt */
    fresh();
    run(FULL, false, 2, 0, 3000);
    CHECK(last == 0 && st.mode == TH_INIT, "Start mit vollem Gas: bleibt gesperrt");
    run(IDLE, false, 2, 0, 800);
    CHECK(st.mode == TH_RUN, "Gas losgelassen: Freigabe");

    /* 3. Totzone */
    started();
    run(IDLE + 40, false, 2, 0, 500);
    CHECK(last == 0, "kleine Bewegung im Leerlauf (Totzone) bleibt 0");

    /* 4. Vollgas Stufe 3: Rampe, monoton, Endwert 1000 */
    started();
    int16_t prev = 0;
    bool mono = true;
    for (int t = 0; t < 3000; t += 10) {
        last = throttle_update(&st, FULL, false, 2, 0, 10);
        if (last < prev) mono = false;
        prev = last;
    }
    CHECK(mono, "Rampe steigt nie rueckwaerts");
    CHECK(last == 1000, "Vollgas, Stufe 3: Endwert 1000");

    /* 5. Rampe dauert ungefaehr ramp_up_ms */
    started();
    int t_full = 0;
    for (int t = 0; t < 5000; t += 10) {
        last = throttle_update(&st, FULL, false, 2, 0, 10);
        if (last >= 1000) { t_full = t; break; }
    }
    CHECK(t_full >= 1400 && t_full <= 2000, "Rampe 0 -> 100 % dauert ca. 1,5 s");

    /* 6. Fahrstufen begrenzen */
    started();
    run(FULL, false, 0, 0, 4000);
    CHECK(last == 500, "Stufe 1 begrenzt auf 500");
    run(FULL, false, 1, 0, 4000);
    CHECK(last == 750, "Stufe 2 begrenzt auf 750");

    /* 7. Loslassen: sanft auf 0 (kein Sprung) */
    started();
    run(FULL, false, 2, 0, 3000);
    last = throttle_update(&st, IDLE, false, 2, 0, 10);
    CHECK(last > 900, "Loslassen: nach 10 ms noch >900 (sanft)");
    run(IDLE, false, 2, 0, 1200);
    CHECK(last == 0, "Loslassen: nach 1,2 s bei 0");

    /* 8. Signalverlust (Kabel ab -> ADC ~0): sofort 0 */
    started();
    run(FULL, false, 2, 0, 3000);
    last = throttle_update(&st, 0, false, 2, 0, 10);
    CHECK(last == 0 && st.mode == TH_FAULT, "Kabelbruch: sofort 0 (Notabschaltung)");
    /* Signal kommt zurueck, Gas aber noch gedrueckt -> bleibt gesperrt */
    run(FULL, false, 2, 0, 3000);
    CHECK(last == 0 && st.mode == TH_FAULT, "Signal wieder da, Gas gedrueckt: bleibt gesperrt");
    run(IDLE, false, 2, 0, 2000);
    CHECK(st.mode == TH_RUN, "Gas losgelassen: Wiederanlauf");

    /* 9. Kurzschluss nach oben */
    started();
    run(FULL, false, 2, 0, 3000);
    last = throttle_update(&st, 4095, false, 2, 0, 10);
    CHECK(last == 0 && st.mode == TH_FAULT, "ADC 4095 (Kurzschluss): sofort 0");

    /* 10. Rueckwaerts: waehrend der Fahrt ignoriert */
    started();
    run(FULL, false, 2, 0, 3000);
    run(FULL, true, 2, 50, 500);
    CHECK(last == 1000, "Rueckwaerts-Schalter waehrend der Fahrt: ignoriert");
    run(IDLE, true, 2, 50, 2000);
    CHECK(last == 0 && !st.dir_rev, "Gas los, aber noch rollend: Richtung bleibt vorwaerts");
    run(IDLE, true, 2, 0, 200);
    CHECK(st.dir_rev, "Stillstand + Gas im Leerlauf: Richtung wechselt");
    run(FULL, true, 2, 0, 4000);
    CHECK(last == -500, "Rueckwaerts begrenzt auf -500");

    /* 11. Schalter-Entprellung: kurzer Stoerimpuls (20 ms) wird ignoriert */
    started();
    run(IDLE, false, 2, 0, 100);
    run(IDLE, true, 2, 0, 20);
    run(IDLE, false, 2, 0, 200);
    CHECK(!st.dir_rev, "20-ms-Impuls am Rueckwaerts-Schalter: ignoriert");

    /* 12. Stufe waehrend der Fahrt runterschalten: weich, kein Sprung */
    started();
    run(FULL, false, 2, 0, 3000);
    last = throttle_update(&st, FULL, false, 0, 0, 10);
    run(FULL, false, 0, 0, 100);
    CHECK(last > 900, "Stufe runter: kein Sprung (Rampe)");
    run(FULL, false, 0, 0, 3000);
    CHECK(last == 500, "Stufe runter: landet bei 500");

    /* Stufe weit ueber 1000 (frei einstellbar): Ausgabe bleibt in int16, kein Vorzeichen-Ueberlauf */
    started();
    cfg.gear_permille[2] = 60000; cfg.ramp_up_ms = 0;
    run(FULL, false, 2, 0, 1000);
    CHECK(last == 32767, "Stufe 60000: Ausgabe 32767 statt Ueberlauf ins Negative");
    started();
    cfg.gear_permille[2] = 3000;
    run(FULL, false, 2, 0, 6000);
    CHECK(last == 3000, "Stufe 3000 (ueber 1000) wird unveraendert ausgegeben");
    started();
    cfg.ramp_up_ms = 0; cfg.ramp_down_ms = 0;
    run(FULL, false, 2, 0, 1000);
    CHECK(last == 1000, "Rampe 0 = sofort volle Leistung");

    printf("\n%s (%d Fehler)\n", fails ? "FEHLGESCHLAGEN" : "ALLE TESTS BESTANDEN", fails);
    return fails ? 1 : 0;
}
