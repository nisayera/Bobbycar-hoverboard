/* test_swdflash.c - PC-Tests fuer swdflash.c gegen einen bitgenau simulierten GD32 (SWD-DP, MEM-AP, Flash-Controller) */
#include "swdflash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s (Zeile %d)\n", m, __LINE__); fails++; } else printf("ok:   %s\n", m); } while (0)

#include "swd_sim.h"

static void s_clk(void *c, int l) { (void)c; swdsim_clk(l); }
static void s_out(void *c, int l) { (void)c; swdsim_out(l); }
static void s_dir(void *c, int o) { (void)c; swdsim_dir(o); }
static int  s_in(void *c) { (void)c; return swdsim_in(); }
static void s_delay(void *c) { (void)c; }
static const swd_io_t IO = { s_clk, s_out, s_dir, s_in, s_delay, 0 };

/* ================= Tests ================= */
static uint8_t *make_bin(uint32_t len, unsigned seed)
{
    uint8_t *b = malloc(len);
    srand(seed);
    for (uint32_t i = 0; i < len; i++) b[i] = (uint8_t)rand();
    b[0] = 0x00; b[1] = 0x10; b[2] = 0x00; b[3] = 0x20;   /* Stack 0x20001000 */
    b[4] = 0xC1; b[5] = 0x00; b[6] = 0x00; b[7] = 0x08;   /* Reset 0x080000C1 */
    return b;
}

static int run_job(flash_job_t *j, int *pct_ok)
{
    int last = -1, steps = 0;
    *pct_ok = 1;
    while (flash_job_step(j)) {
        int p = flash_job_percent(j);
        if (p < last) *pct_ok = 0;
        last = p;
        if (++steps > 100000) break;
    }
    return steps;
}

int main(void)
{
    flash_job_t j;
    int pct_ok;
    uint8_t *bin;
    char msg[160];

    /* 1. normaler Ablauf, 30 KB */
    tgt_init();
    bin = make_bin(30000, 1);
    CHECK(flash_job_start(&j, &IO, bin, 30000), "gueltige Datei angenommen");
    run_job(&j, &pct_ok);
    snprintf(msg, sizeof msg, "30 KB geflasht: Status FERTIG (%s)", j.msg);
    CHECK(j.state == FJ_DONE, msg);
    CHECK(memcmp(T.flash, bin, 30000) == 0, "Flash-Inhalt stimmt Byte fuer Byte");
    CHECK(T.flash[30000] == 0xFF && T.flash[30719] == 0xFF, "Rest der letzten Seite leer (0xFF)");
    CHECK(T.resets == 1 && T.dhcsr == 0, "Platine neu gestartet, Prozessor freigegeben");
    CHECK((T.fmc_cr & 0x80) && T.conflict == 0, "Flash wieder gesperrt, keine Leitungskonflikte");
    CHECK(pct_ok && flash_job_percent(&j) == 100, "Fortschritt steigt bis 100 %");
    CHECK(j.idcode == 0x2BA01477u && j.dev_id == 0x410 && j.flash_kb == 64, "Chip erkannt (IDCODE, ID 410, 64 KB)");
    printf("      (%d SWD-Zugriffe)\n", T.transactions);
    free(bin);

    /* 2. alte Firmware drauf, ungerade Laenge */
    tgt_init();
    memset(T.flash, 0x5A, 40 * 1024);
    bin = make_bin(12345, 2);
    flash_job_start(&j, &IO, bin, 12345);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_DONE && memcmp(T.flash, bin, 12345) == 0 && T.flash[12345] == 0xFF,
          "alte Firmware ueberschrieben, ungerade Laenge mit 0xFF aufgefuellt");
    CHECK(T.flash[13 * 1024] == 0x5A, "Seiten hinter der Datei bleiben unberuehrt");
    free(bin);

    /* 3. WAIT-Antworten */
    tgt_init();
    T.wait_every = 7;
    bin = make_bin(5000, 3);
    flash_job_start(&j, &IO, bin, 5000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_DONE && memcmp(T.flash, bin, 5000) == 0, "jeder 7. AP-Zugriff WAIT: trotzdem korrekt");
    free(bin);

    /* 4. falsche Dateien */
    {
        uint8_t txt[200];
        memset(txt, 'A', sizeof txt);
        CHECK(!flash_job_start(&j, &IO, txt, sizeof txt) && strstr(j.msg, "keine gueltige"), "Textdatei abgelehnt");
        CHECK(!flash_job_start(&j, &IO, txt, 10), "zu kleine Datei abgelehnt");
        CHECK(!flash_job_start(&j, &IO, NULL, 0), "leere Datei abgelehnt");
    }

    /* 5. nichts angeschlossen */
    tgt_init();
    T.connected = 0;
    bin = make_bin(4000, 4);
    flash_job_start(&j, &IO, bin, 4000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "keine Antwort"), "keine Platine: Fehler 'keine Antwort'");
    CHECK(T.host_dir == 0, "SWDIO danach wieder Eingang");
    free(bin);

    /* 6. Ausleseschutz */
    tgt_init();
    T.fmc_obr = 0x2;
    bin = make_bin(4000, 5);
    flash_job_start(&j, &IO, bin, 4000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "Ausleseschutz") && T.flash[0] == 0xFF, "Ausleseschutz: Abbruch, nichts geloescht");
    CHECK(T.dhcsr == 0, "Prozessor nach Abbruch wieder freigegeben");
    free(bin);

    /* 7. unbekannter Chip */
    tgt_init();
    T.dbg_id = 0x10006440;
    bin = make_bin(4000, 6);
    flash_job_start(&j, &IO, bin, 4000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "unbekannter Chip"), "unbekannter Chip (ID 440): Abbruch");
    free(bin);

    /* 8. Datei groesser als Flash */
    tgt_init();
    T.fsize = 32;
    bin = make_bin(40000, 7);
    flash_job_start(&j, &IO, bin, 40000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "groesser als der Flash") && T.flash[0] == 0xFF, "Datei > Flash: Abbruch vor dem Loeschen");
    free(bin);

    /* 9. Schreibschutz */
    tgt_init();
    T.wrprot = 1;
    bin = make_bin(4000, 8);
    flash_job_start(&j, &IO, bin, 4000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "Schreibschutz"), "Schreibschutz: Fehler mit Meldung");
    free(bin);

    /* 10. Pruefung erkennt Fehler */
    tgt_init();
    T.corrupt_at = 2050;
    bin = make_bin(6000, 9);
    flash_job_start(&j, &IO, bin, 6000);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_ERROR && strstr(j.msg, "Pruefung fehlgeschlagen bei 0x08000800"), "verfaelschtes Byte: Pruefung schlaegt an (richtige Adresse)");
    CHECK(T.resets == 0, "bei Fehler kein Neustart der Platine");
    free(bin);

    /* 11. nur verbinden */
    tgt_init();
    CHECK(flash_probe(&j, &IO) && strstr(j.msg, "410") && T.dhcsr == 0 && T.resets == 0, "Verbindung testen: erkannt, laeuft weiter, kein Neustart");
    tgt_init();
    T.connected = 0;
    CHECK(!flash_probe(&j, &IO) && strstr(j.msg, "keine Antwort"), "Verbindung testen ohne Platine: Fehler");

    /* 12. volle 64 KB */
    tgt_init();
    bin = make_bin(65536, 10);
    flash_job_start(&j, &IO, bin, 65536);
    run_job(&j, &pct_ok);
    CHECK(j.state == FJ_DONE && memcmp(T.flash, bin, 65536) == 0, "volle 64 KB geflasht und geprueft");
    free(bin);

    printf("%s\n", fails ? "FEHLGESCHLAGEN" : "ALLE TESTS BESTANDEN");
    return fails;
}
