/* swd_sim.h - bitgenau simulierter GD32 (SWD-DP, MEM-AP, Flash-Controller) fuer PC-Tests. Nicht fuer den ESP32. */
#ifndef SWD_SIM_H
#define SWD_SIM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define FLASH_SIZE (64 * 1024)

typedef struct {
    /* Leitung */
    int clk, host_dir, host_bit, tgt_drive, tgt_bit, conflict;
    /* SWD-Zustand */
    int connected;                    /* Chip angeschlossen? */
    int ones, reset_pending, reset_seen;
    enum { T_IDLE, T_REQ, T_SEND, T_SKIP, T_WDATA, T_SKIP_IDLE } ph;
    uint32_t req; int nreq;
    int outq[40]; int nout, iout;
    uint32_t wdata; int nw; int w_ap, w_addr;
    int ack_after;                    /* Quittung, die nach dem Senden gilt */
    /* Register */
    uint32_t ctrl, select, rdbuff, csw, tar;
    int wait_every, acc_count;
    /* Speicher */
    uint8_t flash[FLASH_SIZE];
    uint32_t fmc_cr, fmc_sr, fmc_ar, fmc_obr; int key_state;
    uint32_t dhcsr, demcr; int resets;
    uint32_t dbg_id, fsize;
    int corrupt_at;                   /* Fehler einbauen: dieses Byte wird beim Schreiben verfaelscht */
    int wrprot;
    int transactions;
} target_t;

extern target_t T;
void tgt_init(void);
void swdsim_clk(int level);
void swdsim_out(int level);
void swdsim_dir(int output);
int  swdsim_in(void);
#ifdef __cplusplus
}
#endif
#endif
