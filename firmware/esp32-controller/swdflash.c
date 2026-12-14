#include "swdflash.h"
#include <stdio.h>
#include <string.h>

/* ---------------- SWD-Bitebene ---------------- */

#define ACK_OK    1
#define ACK_WAIT  2
#define ACK_FAULT 4

/* DP-Register */
#define DP_IDCODE  0x0   /* lesen  */
#define DP_ABORT   0x0   /* schreiben */
#define DP_CTRL    0x4
#define DP_SELECT  0x8
#define DP_RDBUFF  0xC
/* MEM-AP-Register (Bank 0) */
#define AP_CSW     0x0
#define AP_TAR     0x4
#define AP_DRW     0xC

#define CSW_BASE   0x23000000u
#define CSW_WORD   (CSW_BASE | 0x02u)
#define CSW_HALF   (CSW_BASE | 0x01u)
#define CSW_INC    0x10u

/* Cortex-M und Flash-Controller (STM32F1 / GD32F1x0 gleich aufgebaut) */
#define DHCSR      0xE000EDF0u
#define DEMCR      0xE000EDFCu
#define AIRCR      0xE000ED0Cu
#define DBGMCU_ID  0xE0042000u
#define FSIZE_REG  0x1FFFF7E0u
#define FMC_KEYR   0x40022004u
#define FMC_SR     0x4002200Cu
#define FMC_CR     0x40022010u
#define FMC_AR     0x40022014u
#define FMC_OBR    0x4002201Cu
#define SR_BSY     0x01u
#define SR_PGERR   0x04u
#define SR_WRPERR  0x10u
#define SR_EOP     0x20u
#define CR_PG      0x01u
#define CR_PER     0x02u
#define CR_STRT    0x40u
#define CR_LOCK    0x80u

#define WAIT_RETRIES 200

static void bit_out(const swd_io_t *io, int b)
{
    io->dio_out(io->ctx, b);
    io->clk(io->ctx, 0);
    io->delay(io->ctx);
    io->clk(io->ctx, 1);
    io->delay(io->ctx);
}

static int bit_in(const swd_io_t *io)
{
    int b;
    io->clk(io->ctx, 0);
    io->delay(io->ctx);
    b = io->dio_in(io->ctx) ? 1 : 0;
    io->clk(io->ctx, 1);
    io->delay(io->ctx);
    return b;
}

static void bits_out(const swd_io_t *io, uint32_t v, int n)
{
    for (int i = 0; i < n; i++) bit_out(io, (v >> i) & 1u);
}

static void turnaround_in(const swd_io_t *io)
{
    io->dio_dir(io->ctx, 0);
    io->clk(io->ctx, 0);
    io->delay(io->ctx);
    io->clk(io->ctx, 1);
    io->delay(io->ctx);
}

static void turnaround_out(const swd_io_t *io)
{
    io->clk(io->ctx, 0);
    io->delay(io->ctx);
    io->clk(io->ctx, 1);
    io->delay(io->ctx);
    io->dio_dir(io->ctx, 1);
}

static int parity32(uint32_t v)
{
    v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1;
    return (int)(v & 1u);
}

static void line_reset(const swd_io_t *io)
{
    io->dio_dir(io->ctx, 1);
    for (int i = 0; i < 56; i++) bit_out(io, 1);
}

static void idle(const swd_io_t *io, int n)
{
    for (int i = 0; i < n; i++) bit_out(io, 0);
}

/* Eine SWD-Uebertragung. Liefert die Quittung (ACK_OK, ACK_WAIT, ACK_FAULT oder anderes = keine Antwort). */
static int xfer_once(const swd_io_t *io, int ap, int rnw, uint8_t addr, uint32_t *data)
{
    uint8_t a2 = (addr >> 2) & 1u, a3 = (addr >> 3) & 1u;
    uint8_t req = (uint8_t)(1u | (ap << 1) | (rnw << 2) | (a2 << 3) | (a3 << 4) |
                            (((ap ^ rnw ^ a2 ^ a3) & 1u) << 5) | (0u << 6) | (1u << 7));
    int ack = 0;

    bits_out(io, req, 8);
    turnaround_in(io);
    for (int i = 0; i < 3; i++) ack |= bit_in(io) << i;

    if (ack == ACK_OK) {
        if (rnw) {
            uint32_t v = 0;
            int p;
            for (int i = 0; i < 32; i++) v |= (uint32_t)bit_in(io) << i;
            p = bit_in(io);
            turnaround_out(io);
            idle(io, 2);
            if (p != parity32(v)) return -1;               /* Paritaetsfehler */
            *data = v;
        } else {
            turnaround_out(io);
            bits_out(io, *data, 32);
            bit_out(io, parity32(*data));
            idle(io, 8);
        }
    } else {
        turnaround_out(io);
        idle(io, 2);
    }
    return ack;
}

static bool xfer(flash_job_t *j, int ap, int rnw, uint8_t addr, uint32_t *data)
{
    for (int tries = 0; tries < WAIT_RETRIES; tries++) {
        int ack = xfer_once(&j->io, ap, rnw, addr, data);
        if (ack == ACK_OK) return true;
        if (ack == ACK_WAIT) continue;
        if (ack == ACK_FAULT) {
            uint32_t clr = 0x1E;                           /* Fehlerflags loeschen */
            xfer_once(&j->io, 0, 0, DP_ABORT, &clr);
            snprintf(j->msg, sizeof j->msg, "SWD-Fehler (FAULT) bei %s %X", ap ? "AP" : "DP", addr);
        } else if (ack == -1) {
            snprintf(j->msg, sizeof j->msg, "SWD-Paritaetsfehler - Kabel zu lang oder Stoerung");
        } else {
            snprintf(j->msg, sizeof j->msg, "keine Antwort von der Platine (SWD-Kabel, GND, Platine an?)");
        }
        return false;
    }
    snprintf(j->msg, sizeof j->msg, "Platine antwortet immer nur WAIT");
    return false;
}

static bool dp_write(flash_job_t *j, uint8_t a, uint32_t v) { return xfer(j, 0, 0, a, &v); }
static bool dp_read(flash_job_t *j, uint8_t a, uint32_t *v) { return xfer(j, 0, 1, a, v); }

static bool ap_write(flash_job_t *j, uint8_t a, uint32_t v) { return xfer(j, 1, 0, a, &v); }

static bool ap_read(flash_job_t *j, uint8_t a, uint32_t *v)
{
    uint32_t dummy;
    return xfer(j, 1, 1, a, &dummy) && dp_read(j, DP_RDBUFF, v);   /* AP-Lesen ist verzoegert */
}

static bool set_csw(flash_job_t *j, uint32_t csw)
{
    if (j->csw == csw) return true;
    if (!ap_write(j, AP_CSW, csw)) return false;
    j->csw = csw;
    return true;
}

static bool mem_write32(flash_job_t *j, uint32_t addr, uint32_t v)
{
    return set_csw(j, CSW_WORD) && ap_write(j, AP_TAR, addr) && ap_write(j, AP_DRW, v);
}

static bool mem_read32(flash_job_t *j, uint32_t addr, uint32_t *v)
{
    return set_csw(j, CSW_WORD) && ap_write(j, AP_TAR, addr) && ap_read(j, AP_DRW, v);
}

static bool fail(flash_job_t *j, const char *m)
{
    if (m) snprintf(j->msg, sizeof j->msg, "%s", m);
    j->state = FJ_ERROR;
    return false;
}

/* Wartet, bis der Flash-Controller fertig ist, und prueft auf Fehler. */
static bool fmc_wait(flash_job_t *j, const char *what)
{
    uint32_t sr = SR_BSY;
    for (int i = 0; i < 2000 && (sr & SR_BSY); i++)
        if (!mem_read32(j, FMC_SR, &sr)) return fail(j, NULL);
    if (sr & SR_BSY) return fail(j, "Flash-Controller bleibt beschaeftigt");
    if (sr & (SR_PGERR | SR_WRPERR)) {
        snprintf(j->msg, sizeof j->msg, "%s fehlgeschlagen (%s)", what,
                 (sr & SR_WRPERR) ? "Schreibschutz" : "Speicher nicht leer");
        mem_write32(j, FMC_SR, SR_PGERR | SR_WRPERR | SR_EOP);
        return fail(j, NULL);
    }
    return mem_write32(j, FMC_SR, SR_PGERR | SR_WRPERR | SR_EOP) || fail(j, NULL);
}

/* Verbinden, Prozessor anhalten, Chip erkennen. */
static bool connect(flash_job_t *j)
{
    uint32_t v = 0;

    j->csw = 0xFFFFFFFFu;
    j->idcode = 0;
    line_reset(&j->io);
    bits_out(&j->io, 0xE79E, 16);                          /* JTAG -> SWD */
    line_reset(&j->io);
    idle(&j->io, 4);

    if (!dp_read(j, DP_IDCODE, &v)) return fail(j, NULL);
    j->idcode = v;
    if ((v & 0x0FFFFFFFu) != 0x0BA01477u)
        return snprintf(j->msg, sizeof j->msg, "unbekannter Prozessor (IDCODE %08lX)", (unsigned long)v), fail(j, NULL);

    if (!dp_write(j, DP_ABORT, 0x1E)) return fail(j, NULL);
    if (!dp_write(j, DP_CTRL, 0x50000000u)) return fail(j, NULL);    /* Debug- und Systemstrom an */
    for (int i = 0; i < 100; i++) {
        if (!dp_read(j, DP_CTRL, &v)) return fail(j, NULL);
        if ((v & 0xA0000000u) == 0xA0000000u) break;
    }
    if ((v & 0xA0000000u) != 0xA0000000u) return fail(j, "Debug-Schnittstelle startet nicht");
    if (!dp_write(j, DP_SELECT, 0)) return fail(j, NULL);

    if (!mem_write32(j, DHCSR, 0xA05F0003u)) return fail(j, NULL);  /* Prozessor anhalten */
    for (int i = 0; i < 100; i++) {
        if (!mem_read32(j, DHCSR, &v)) return fail(j, NULL);
        if (v & (1u << 17)) break;                                  /* S_HALT */
    }
    j->halted = true;
    if (!(v & (1u << 17))) return fail(j, "Prozessor laesst sich nicht anhalten");

    if (!mem_read32(j, DBGMCU_ID, &v)) return fail(j, NULL);
    j->dev_id = v & 0xFFFu;
    if (j->dev_id != 0x410 && j->dev_id != 0x412) {
        snprintf(j->msg, sizeof j->msg, "unbekannter Chip (ID %03lX) - nur GD32F130/STM32F103-Klasse", (unsigned long)j->dev_id);
        return fail(j, NULL);
    }
    j->page_size = 1024;

    if (!mem_read32(j, FSIZE_REG, &v)) return fail(j, NULL);
    j->flash_kb = v & 0xFFFFu;
    if (j->flash_kb < 16 || j->flash_kb > 128) j->flash_kb = 64;          /* unplausibel -> 64 KB */

    if (!mem_read32(j, FMC_OBR, &v)) return fail(j, NULL);
    if (v & 0x2u) return fail(j, "Ausleseschutz aktiv - erst mit ST-Link entsperren (docs/2, Abschnitt 2.4)");
    return true;
}

static bool unlock(flash_job_t *j)
{
    uint32_t cr;
    if (!mem_read32(j, FMC_CR, &cr)) return fail(j, NULL);
    if (cr & CR_LOCK) {
        if (!mem_write32(j, FMC_KEYR, 0x45670123u) || !mem_write32(j, FMC_KEYR, 0xCDEF89ABu)) return fail(j, NULL);
        if (!mem_read32(j, FMC_CR, &cr)) return fail(j, NULL);
        if (cr & CR_LOCK) return fail(j, "Flash laesst sich nicht entsperren");
    }
    return mem_write32(j, FMC_SR, SR_PGERR | SR_WRPERR | SR_EOP) || fail(j, NULL);
}

/* Prozessor freigeben und neu starten. */
static void release(flash_job_t *j, bool reset)
{
    char keep[sizeof j->msg];
    memcpy(keep, j->msg, sizeof keep);                         /* Fehlermeldung nicht ueberschreiben */
    mem_write32(j, FMC_CR, CR_LOCK);
    mem_write32(j, DEMCR, 0);
    mem_write32(j, DHCSR, 0xA05F0000u);
    if (reset) mem_write32(j, AIRCR, 0x05FA0004u);                 /* Neustart; Antwort kann fehlen */
    j->io.dio_dir(j->io.ctx, 0);
    j->halted = false;
    memcpy(j->msg, keep, sizeof keep);
}

/* ---------------- Auftrag ---------------- */

static uint16_t half_at(const flash_job_t *j, uint32_t off)
{
    uint8_t lo = off < j->len ? j->data[off] : 0xFF;
    uint8_t hi = off + 1 < j->len ? j->data[off + 1] : 0xFF;
    return (uint16_t)(lo | (hi << 8));
}

static uint32_t word_at(const flash_job_t *j, uint32_t off)
{
    return (uint32_t)half_at(j, off) | ((uint32_t)half_at(j, off + 2) << 16);
}

bool flash_job_start(flash_job_t *j, const swd_io_t *io, const uint8_t *data, uint32_t len)
{
    uint32_t sp, rv;

    memset(j, 0, sizeof *j);
    j->io = *io;
    j->data = data;
    j->len = len;
    if (!data || len < 64) return fail(j, "Datei zu klein - keine Firmware");
    if (len > 128u * 1024u) return fail(j, "Datei zu gross (mehr als 128 KB)");
    sp = word_at(j, 0);
    rv = word_at(j, 4);
    if ((sp & 0xFFF00000u) != 0x20000000u || (rv & 0xFF000000u) != 0x08000000u || !(rv & 1u))
        return fail(j, "keine gueltige Firmware fuer die Platine (.bin aus BinariesReadyToFlash nehmen)");
    j->state = FJ_CONNECT;
    snprintf(j->msg, sizeof j->msg, "verbinde");
    return true;
}

bool flash_job_step(flash_job_t *j)
{
    uint32_t addr, end, v;

    switch (j->state) {
    case FJ_CONNECT:
        if (!connect(j)) {
            if (j->halted) release(j, false);                  /* angehalten -> wieder laufen lassen */
            j->io.dio_dir(j->io.ctx, 0);
            return false;
        }
        if (j->len > j->flash_kb * 1024u) {
            snprintf(j->msg, sizeof j->msg, "Datei (%lu Bytes) groesser als der Flash (%lu KB)",
                     (unsigned long)j->len, (unsigned long)j->flash_kb);
            release(j, false);
            return fail(j, NULL);
        }
        if (!unlock(j)) { release(j, false); return false; }
        j->pos = 0;
        j->state = FJ_ERASE;
        snprintf(j->msg, sizeof j->msg, "loesche");
        return true;

    case FJ_ERASE:
        addr = SWD_FLASH_BASE + j->pos;
        if (!mem_write32(j, FMC_CR, CR_PER) || !mem_write32(j, FMC_AR, addr) ||
            !mem_write32(j, FMC_CR, CR_PER | CR_STRT) || !fmc_wait(j, "Loeschen")) {
            j->state = FJ_ERROR;
            release(j, false);
            return false;
        }
        j->pos += j->page_size;
        if (j->pos >= j->len) {
            mem_write32(j, FMC_CR, 0);
            j->pos = 0;
            j->state = FJ_PROGRAM;
            snprintf(j->msg, sizeof j->msg, "schreibe");
        }
        return true;

    case FJ_PROGRAM:
        addr = SWD_FLASH_BASE + j->pos;
        end = j->pos + j->page_size;
        if (end > ((j->len + 1u) & ~1u)) end = (j->len + 1u) & ~1u;
        if (!mem_write32(j, FMC_CR, CR_PG) || !set_csw(j, CSW_HALF | CSW_INC) || !ap_write(j, AP_TAR, addr)) {
            j->state = FJ_ERROR; release(j, false); return false;
        }
        for (uint32_t off = j->pos; off < end; off += 2) {
            uint32_t h = half_at(j, off);
            if (!ap_write(j, AP_DRW, h << ((off & 2u) * 8u))) { j->state = FJ_ERROR; release(j, false); return false; }
        }
        if (!fmc_wait(j, "Schreiben")) { release(j, false); return false; }
        j->pos = end;
        if (j->pos >= j->len) {
            mem_write32(j, FMC_CR, 0);
            j->pos = 0;
            j->state = FJ_VERIFY;
            snprintf(j->msg, sizeof j->msg, "pruefe");
        }
        return true;

    case FJ_VERIFY:
        addr = SWD_FLASH_BASE + j->pos;
        end = j->pos + j->page_size;
        if (end > ((j->len + 3u) & ~3u)) end = (j->len + 3u) & ~3u;
        if (!set_csw(j, CSW_WORD | CSW_INC) || !ap_write(j, AP_TAR, addr)) { j->state = FJ_ERROR; release(j, false); return false; }
        {
            uint32_t dummy;
            if (!xfer(j, 1, 1, AP_DRW, &dummy)) { j->state = FJ_ERROR; release(j, false); return false; }
            for (uint32_t off = j->pos; off < end; off += 4) {
                bool last = off + 4 >= end;
                bool ok = last ? dp_read(j, DP_RDBUFF, &v) : xfer(j, 1, 1, AP_DRW, &v);
                if (!ok) { j->state = FJ_ERROR; release(j, false); return false; }
                if (v != word_at(j, off)) {
                    snprintf(j->msg, sizeof j->msg, "Pruefung fehlgeschlagen bei 0x%08lX - nochmal flashen",
                             (unsigned long)(SWD_FLASH_BASE + off));
                    release(j, false);
                    return fail(j, NULL);
                }
            }
        }
        j->csw = 0xFFFFFFFFu;                                   /* TAR ist weitergelaufen */
        j->pos = end;
        if (j->pos >= j->len) {
            release(j, true);
            j->state = FJ_DONE;
            snprintf(j->msg, sizeof j->msg, "fertig - Platine startet neu");
            return false;
        }
        return true;

    default:
        return false;
    }
}

int flash_job_percent(const flash_job_t *j)
{
    uint32_t total, done;
    if (j->state == FJ_DONE) return 100;
    if (!j->len) return 0;
    total = 3u * j->len;                                        /* loeschen, schreiben, pruefen */
    switch (j->state) {
    case FJ_ERASE:   done = j->pos; break;
    case FJ_PROGRAM: done = j->len + j->pos; break;
    case FJ_VERIFY:  done = 2u * j->len + j->pos; break;
    default:         done = 0; break;
    }
    if (done > total) done = total;
    return (int)(done * 100u / total);
}

const char *flash_state_text(flash_state_t s)
{
    switch (s) {
    case FJ_IDLE:    return "BEREIT";
    case FJ_CONNECT: return "VERBINDE";
    case FJ_ERASE:   return "LOESCHE";
    case FJ_PROGRAM: return "SCHREIBE";
    case FJ_VERIFY:  return "PRUEFE";
    case FJ_DONE:    return "FERTIG";
    case FJ_ERROR:   return "FEHLER";
    }
    return "?";
}

bool flash_probe(flash_job_t *j, const swd_io_t *io)
{
    memset(j, 0, sizeof *j);
    j->io = *io;
    if (!connect(j)) {
        if (j->halted) release(j, false);
        j->io.dio_dir(j->io.ctx, 0);
        return false;
    }
    release(j, false);                                          /* weiterlaufen lassen, kein Neustart */
    snprintf(j->msg, sizeof j->msg, "verbunden: Chip %03lX, %lu KB Flash",
             (unsigned long)j->dev_id, (unsigned long)j->flash_kb);
    j->state = FJ_IDLE;
    return true;
}
