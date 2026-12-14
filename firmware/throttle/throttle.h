/*
 * throttle.h - Gas-Logik fuer das Hoverboard-Fahrzeug
 *
 * Reine Ganzzahl-Logik, ohne Hardware-Zugriff. Laeuft auf dem GD32 und am PC.
 * Pins werden NICHT hier, sondern in der Firmware (defines) gesetzt.
 *
 * Eingaenge pro Aufruf:
 *   adc_raw     12-Bit-ADC-Wert (0..4095) hinter dem 10k/10k-Spannungsteiler
 *   reverse_sw  true = Rueckwaerts-Schalter ein
 *   gear_sw     0..2 = Fahrstufe (Low/Mid/High), schon aus den Schaltern dekodiert
 *   speed_abs   Betrag der Radgeschwindigkeit (Einheit egal, 0 = Stillstand)
 *   dt_ms       Zeit seit dem letzten Aufruf in Millisekunden
 *
 * Ausgang: Sollwert in Promille, -1000..+1000 (negativ = rueckwaerts).
 */
#ifndef THROTTLE_H
#define THROTTLE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t adc_fault_low;      /* darunter: Signal verloren (Kabel ab, 5 V weg) */
    uint16_t adc_fault_high;     /* darueber: Signal verloren (Kurzschluss)       */
    uint16_t adc_idle_nom;       /* erwarteter Wert bei losgelassenem Gas         */
    uint16_t adc_full;           /* erwarteter Wert bei voll gedrehtem Gas        */
    uint16_t idle_window;        /* erlaubte Abweichung vom Leerlaufwert (Start)  */
    uint16_t deadzone_permille;  /* Totzone, 0..1000                              */
    uint8_t  filter_shift;       /* Glaettung: 0 = aus, 3 = ca. 8 Messwerte       */
    uint16_t ramp_up_ms;         /* Zeit 0 -> 100 % beim Gasgeben                 */
    uint16_t ramp_down_ms;       /* Zeit 100 % -> 0 beim Loslassen                */
    uint16_t gear_permille[3];   /* Maximum je Fahrstufe, z. B. 500/750/1000      */
    uint16_t reverse_permille;   /* Maximum beim Rueckwaertsfahren                */
    uint16_t shift_speed_max;    /* Richtungswechsel nur bei Speed <= diesem Wert */
    uint16_t init_ms;            /* Gas muss so lange im Leerlauf sein (Start)    */
    uint16_t fault_clear_ms;     /* ... und nach einem Fehler so lange            */
    uint16_t switch_debounce_ms; /* Schalter muss so lange stabil sein            */
} throttle_config_t;

typedef enum { TH_INIT = 0, TH_RUN = 1, TH_FAULT = 2 } throttle_mode_t;

typedef struct {
    const throttle_config_t *cfg;
    throttle_mode_t mode;
    bool     have_sample;
    int32_t  filt16;        /* gefilterter ADC-Wert * 16 */
    uint16_t idle;          /* gelernter Leerlaufwert    */
    uint32_t ok_ms;         /* Zeit, die das Gas gueltig im Leerlauf war */
    int32_t  out_fp;        /* aktueller Betrag in Promille * 1000       */
    int32_t  target_fp;     /* Wunsch des Gases vor der Rampe (0 = losgelassen), Promille * 1000 */
    bool     dir_rev;       /* aktuell wirksame Richtung */
    bool     rev_cand, rev_stable;
    uint8_t  gear_cand, gear_stable;
    uint32_t rev_ms, gear_ms;
} throttle_state_t;

/* Sinnvolle Startwerte (12 Bit, 3,3 V, Teiler 10k/10k, Hall-Gas 0,8..4,2 V). */
void throttle_default_config(throttle_config_t *c);

void throttle_init(throttle_state_t *s, const throttle_config_t *c);

int16_t throttle_update(throttle_state_t *s, uint16_t adc_raw, bool reverse_sw,
                        uint8_t gear_sw, uint16_t speed_abs, uint16_t dt_ms);

#ifdef __cplusplus
}
#endif

#endif
