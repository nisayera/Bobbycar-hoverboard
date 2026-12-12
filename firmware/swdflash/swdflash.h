/*
 * swdflash.h - Hoverboard-Platine (GD32F130 / STM32F1-kompatibel) per SWD flashen
 *
 * Der ESP32 spricht das SWD-Protokoll selbst (Bitbanging an zwei GPIOs), haelt den Prozessor der
 * Platine an, loescht die benoetigten Flash-Seiten, schreibt die Firmware, prueft sie und startet
 * die Platine neu. Hardwareunabhaengig: Pins und Wartezeit kommen ueber swd_io_t.
 *
 * Ablauf (nicht blockierend, damit Webserver und Regelschleife weiterlaufen):
 *   flash_job_start(&job, &io, bin, len);
 *   while (flash_job_step(&job)) { ... andere Arbeit ... }
 *   job.state == FJ_DONE oder FJ_ERROR (job.msg)
 *
 * Schutz:
 *   - Datei muss wie eine Cortex-M-Firmware aussehen (Stack in RAM, Reset-Vektor im Flash).
 *   - Nur Chips mit 1-KB-Flash-Seiten (ID 0x410/0x412, wie GD32F130C8), Datei <= Flash-Groesse.
 *   - Ausleseschutz aktiv -> Abbruch (dann wie in docs/2 mit ST-Link entsperren).
 *   - Alles wird nach dem Schreiben zurueckgelesen und verglichen.
 */
#ifndef SWDFLASH_H
#define SWDFLASH_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void (*clk)(void *ctx, int level);       /* SWCLK setzen                            */
    void (*dio_out)(void *ctx, int level);   /* SWDIO setzen (nur wenn Ausgang)         */
    void (*dio_dir)(void *ctx, int output);  /* 1 = ESP32 treibt SWDIO, 0 = Eingang     */
    int  (*dio_in)(void *ctx);               /* SWDIO lesen                             */
    void (*delay)(void *ctx);                /* halbe Taktperiode                       */
    void *ctx;
} swd_io_t;

typedef enum {
    FJ_IDLE = 0, FJ_CONNECT, FJ_ERASE, FJ_PROGRAM, FJ_VERIFY, FJ_DONE, FJ_ERROR
} flash_state_t;

#define SWD_FLASH_BASE   0x08000000u

typedef struct {
    swd_io_t       io;
    const uint8_t *data;
    uint32_t       len;
    uint32_t       pos;          /* aktuelle Byte-Position (Loeschen/Schreiben/Pruefen) */
    uint32_t       page_size;
    uint32_t       flash_kb;
    uint32_t       idcode;       /* SWD-DP IDCODE                                    */
    uint32_t       dev_id;       /* DBGMCU Geraete-ID (12 Bit)                         */
    flash_state_t  state;
    char           msg[96];
    /* intern */
    uint32_t       csw;
    uint32_t       select;
    bool           halted;
} flash_job_t;

/* Prueft die Datei und bereitet den Auftrag vor. false = Datei abgelehnt (job->msg). */
bool flash_job_start(flash_job_t *j, const swd_io_t *io, const uint8_t *data, uint32_t len);

/* Erledigt ein Stueck Arbeit (eine Seite). true = noch nicht fertig. */
bool flash_job_step(flash_job_t *j);

/* 0..100 */
int flash_job_percent(const flash_job_t *j);

const char *flash_state_text(flash_state_t s);

/* Nur verbinden und Chip erkennen, ohne etwas zu aendern (fuer "Verbindung testen").
 * Liefert true und fuellt idcode/dev_id/flash_kb, sonst false mit msg. Gibt die Platine danach frei. */
bool flash_probe(flash_job_t *j, const swd_io_t *io);

#ifdef __cplusplus
}
#endif

#endif
