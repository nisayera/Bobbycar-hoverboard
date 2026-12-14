/* swd_sim.c - bitgenau simulierter GD32 fuer PC-Tests (siehe swd_sim.h) */
#include "swd_sim.h"
#include <string.h>

target_t T;

void tgt_init(void)
{
    memset(&T, 0, sizeof T);
    T.connected = 1;
    memset(T.flash, 0xFF, sizeof T.flash);
    T.fmc_cr = 0x80;
    T.dbg_id = 0x20036410;
    T.fsize = 64;
    T.corrupt_at = -1;
}

static uint32_t mem_rd(uint32_t a)
{
    a &= ~3u;
    if (a >= 0x08000000u && a < 0x08000000u + FLASH_SIZE) {
        uint32_t o = a - 0x08000000u;
        return T.flash[o] | (T.flash[o + 1] << 8) | (T.flash[o + 2] << 16) | ((uint32_t)T.flash[o + 3] << 24);
    }
    switch (a) {
    case 0x4002200C: return T.fmc_sr;
    case 0x40022010: return T.fmc_cr;
    case 0x40022014: return T.fmc_ar;
    case 0x4002201C: return T.fmc_obr;
    case 0xE000EDF0: return (T.dhcsr & 0x3) | ((T.dhcsr & 2) ? (1u << 17) : 0);
    case 0xE000EDFC: return T.demcr;
    case 0xE0042000: return T.dbg_id;
    case 0x1FFFF7E0: return T.fsize | 0xFFFF0000u;
    }
    return 0;
}

static void mem_wr(uint32_t a, uint32_t v, int size)
{
    if (a >= 0x08000000u && a < 0x08000000u + FLASH_SIZE) {
        uint32_t o = a - 0x08000000u;
        uint16_t h;
        if (size != 1 || !(T.fmc_cr & 1) || (T.fmc_cr & 0x80)) return;   /* nur Halbwort mit PG, entsperrt */
        if (T.wrprot) { T.fmc_sr |= 0x10; return; }
        h = (uint16_t)(v >> ((a & 2) * 8));
        if (T.flash[o] != 0xFF || T.flash[o + 1] != 0xFF) { T.fmc_sr |= 0x04; return; }
        T.flash[o] = h & 0xFF; T.flash[o + 1] = h >> 8;
        if ((int)o == T.corrupt_at) T.flash[o] ^= 0x01;
        T.fmc_sr |= 0x20;
        return;
    }
    if (size != 2) return;
    switch (a & ~3u) {
    case 0x40022004:
        if (T.key_state == 0 && v == 0x45670123u) T.key_state = 1;
        else if (T.key_state == 1 && v == 0xCDEF89ABu) { T.key_state = 0; T.fmc_cr &= ~0x80u; }
        else T.key_state = 0;
        break;
    case 0x4002200C: T.fmc_sr &= ~(v & 0x34); break;
    case 0x40022010:
        if (T.fmc_cr & 0x80) break;
        T.fmc_cr = v;
        if ((v & 0x42) == 0x42) {                               /* Seite loeschen */
            uint32_t o = (T.fmc_ar - 0x08000000u) & ~1023u;
            if (T.wrprot) T.fmc_sr |= 0x10;
            else if (o < FLASH_SIZE) memset(T.flash + o, 0xFF, 1024);
            T.fmc_sr |= 0x01 | 0x20;                            /* kurz beschaeftigt */
            T.fmc_cr &= ~0x40u;
        }
        break;
    case 0x40022014: T.fmc_ar = v; break;
    case 0xE000EDF0: if ((v >> 16) == 0xA05F) T.dhcsr = v & 0x3; break;
    case 0xE000EDFC: T.demcr = v; break;
    case 0xE000ED0C: if (v == 0x05FA0004u) { T.resets++; T.dhcsr = 0; } break;
    }
}

static uint32_t sr_read_hook(uint32_t a, uint32_t v)
{
    if ((a & ~3u) == 0x4002200C && (T.fmc_sr & 1)) T.fmc_sr &= ~1u;    /* BSY verschwindet nach einem Lesen */
    return v;
}

static int size_of(uint32_t csw) { return csw & 7; }

static void tar_inc(void)
{
    if (((T.csw >> 4) & 3) == 1) T.tar += (size_of(T.csw) == 1) ? 2 : 4;
}

/* Fuehrt eine gueltige Anfrage aus. Liefert Quittung; bei Lesen Daten in *out. */
static int do_req(int ap, int rnw, int addr, uint32_t *out)
{
    if (ap && T.wait_every && (++T.acc_count % T.wait_every) == 0) return 2;   /* WAIT einstreuen */
    T.transactions++;
    if (!ap) {
        if (rnw) {
            switch (addr) {
            case 0x0: *out = 0x2BA01477u; break;
            case 0x4: *out = T.ctrl | ((T.ctrl & 0x50000000u) << 1); break;
            case 0x8: *out = T.select; break;
            case 0xC: *out = T.rdbuff; break;
            }
        }
        return 1;
    }
    if (rnw) {
        *out = T.rdbuff;                                        /* verzoegertes Lesen */
        switch (addr) {
        case 0x0: T.rdbuff = T.csw; break;
        case 0x4: T.rdbuff = T.tar; break;
        case 0xC: T.rdbuff = sr_read_hook(T.tar, mem_rd(T.tar)); tar_inc(); break;
        }
    }
    return 1;
}

static void do_write(int ap, int addr, uint32_t v)
{
    if (!ap) {
        if (addr == 0x4) T.ctrl = v;
        else if (addr == 0x8) T.select = v;
        return;
    }
    switch (addr) {
    case 0x0: T.csw = v; break;
    case 0x4: T.tar = v; break;
    case 0xC: mem_wr(T.tar, v, size_of(T.csw)); tar_inc(); break;
    }
}

static int par(uint32_t v) { int p = 0; while (v) { p ^= v & 1; v >>= 1; } return p; }

static void queue_bits(uint32_t v, int n) { for (int i = 0; i < n; i++) T.outq[T.nout++] = (v >> i) & 1; }

static void rising_edge(void)
{
    int bit = T.host_dir ? T.host_bit : -1;
    if (T.host_dir && T.tgt_drive) T.conflict++;

    if (!T.connected) return;

    if (bit == 1) {
        if (++T.ones >= 50) { T.reset_pending = 1; T.reset_seen = 1; T.ph = T_IDLE; T.tgt_drive = 0; }
    } else if (bit == 0) {
        T.ones = 0;
        if (T.reset_pending) { T.reset_pending = 0; return; }
    }
    if (T.reset_pending) return;

    switch (T.ph) {
    case T_IDLE:
        if (bit == 1) { T.ph = T_REQ; T.req = 1; T.nreq = 1; }
        break;
    case T_REQ:
        if (bit < 0) { T.ph = T_IDLE; break; }
        T.req |= (uint32_t)bit << T.nreq;
        if (++T.nreq == 8) {
            int ap = (T.req >> 1) & 1, rnw = (T.req >> 2) & 1, a = ((T.req >> 3) & 3) << 2;
            int ok = (T.req & 1) && !((T.req >> 6) & 1) && ((T.req >> 7) & 1) &&
                     (((T.req >> 5) & 1) == (ap ^ rnw ^ ((T.req >> 3) & 1) ^ ((T.req >> 4) & 1)));
            uint32_t d = 0;
            int ack;
            if (!ok || !T.reset_seen) { T.ph = T_IDLE; break; }
            ack = do_req(ap, rnw, a, &d);
            T.nout = 0; T.iout = 0;
            queue_bits(ack, 3);
            if (ack == 1 && rnw) { queue_bits(d, 32); T.outq[T.nout++] = par(d); }
            T.ack_after = (ack == 1 && !rnw) ? 1 : 0;
            T.w_ap = ap; T.w_addr = a;
            T.ph = T_SEND;
        }
        break;
    case T_SEND:
        if (T.iout < T.nout) { T.tgt_drive = 1; T.tgt_bit = T.outq[T.iout++]; }
        else { T.tgt_drive = 0; T.ph = T.ack_after ? T_SKIP : T_SKIP_IDLE; }
        break;
    case T_SKIP:
        T.ph = T_WDATA; T.nw = 0; T.wdata = 0;
        break;
    case T_SKIP_IDLE:
        T.ph = T_IDLE;
        break;
    case T_WDATA:
        if (bit < 0) { T.ph = T_IDLE; break; }
        if (T.nw < 32) T.wdata |= (uint32_t)bit << T.nw;
        if (++T.nw == 33) {
            if (bit == par(T.wdata)) do_write(T.w_ap, T.w_addr, T.wdata);
            T.ph = T_IDLE;
        }
        break;
    }
}

/* Leitungen */
void swdsim_clk(int l) { if (!T.clk && l) rising_edge(); T.clk = l; }
void swdsim_out(int l) { T.host_bit = l; }
void swdsim_dir(int o) { T.host_dir = o; }
int  swdsim_in(void) { if (T.tgt_drive) return T.tgt_bit; return T.host_dir ? T.host_bit : 1; }

