/*
 * wheelie.h - Wheelie-Kontrolle (Anti-Wheelie) fuer das Hoverboard-Fahrzeug
 *
 * Hebt beim Gasgeben die Front ab, nimmt diese Logik vorwaerts Leistung weg, bis die Front wieder
 * unten ist. Grundlage ist der Neigungswinkel (Pitch) aus einem Lagesensor (MPU-6050):
 * Beschleunigungssensor + Drehratensensor, zusammengefuehrt mit einem Komplementaerfilter.
 *
 * Hardwareunabhaengig (Fliesskomma, fuer den ESP32 und den PC). Das Auslesen des Sensors macht
 * der Sketch und uebergibt die Messwerte in wheelie_imu_t.
 *
 * Ablauf pro Regelschritt (z. B. alle 20 ms):
 *   cmd = throttle_update(...);                         // -1000..1000 aus der Gas-Logik
 *   cmd = wheelie_update(&w, imu_ok ? &imu : NULL, cmd, stillstand, wheel_acc_g, dt_ms);
 *
 * Verhalten:
 *   - Neigung (plus Vorhersage aus der Drehrate) unter start_deg: keine Begrenzung.
 *   - zwischen start_deg und full_deg: Vorwaerts-Sollwert wird linear bis auf 0 begrenzt.
 *   - Begrenzung greift sofort, wird danach in recover_ms wieder freigegeben (kein erneutes Aufsteigen).
 *   - Neigung ueber tip_deg (Fahrzeug umgekippt/hochgestellt): beide Richtungen 0, bis es wieder steht.
 *   - Sensor fehlt oder faellt aus (bei eingeschalteter Kontrolle): Leistung wird in 1 s auf
 *     imu_lost_permille begrenzt - man merkt es, faehrt aber nicht ungeschuetzt mit voller Leistung.
 *   - Rueckwaerts wird nur beim Umkippen begrenzt.
 */
#ifndef WHEELIE_H
#define WHEELIE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Welche Sensor-Achse zeigt in Fahrtrichtung (Sensor flach, Bauteilseite nach oben). */
typedef enum { WH_AXIS_PX = 0, WH_AXIS_NX = 1, WH_AXIS_PY = 2, WH_AXIS_NY = 3 } wheelie_axis_t;

typedef struct {
    bool     enabled;
    uint8_t  axis;              /* wheelie_axis_t                                        */
    float    start_deg;         /* ab hier wird begrenzt                                 */
    float    full_deg;          /* hier ist vorwaerts 0                                  */
    float    tip_deg;           /* darueber gilt das Fahrzeug als umgekippt              */
    float    lookahead_s;       /* Vorhersage: Neigung + Drehrate * lookahead            */
    uint16_t recover_ms;        /* Zeit fuer die Freigabe von 0 auf 100 %                */
    float    filter_tau_s;      /* Zeitkonstante Komplementaerfilter (groesser = Kreisel zaehlt mehr) */
    uint16_t imu_timeout_ms;    /* so lange ohne gueltige Messung -> Sensor gilt als ausgefallen */
    uint16_t imu_lost_permille; /* Begrenzung bei fehlendem/ausgefallenem Sensor          */
} wheelie_config_t;

typedef struct {
    float ax, ay, az;           /* Beschleunigung in g (Sensor-Achsen)    */
    float gx, gy, gz;           /* Drehrate in Grad/s (Sensor-Achsen)     */
} wheelie_imu_t;

typedef enum {
    WH_OFF = 0,        /* ausgeschaltet                         */
    WH_NO_IMU = 1,     /* eingeschaltet, Sensor nie gefunden    */
    WH_READY = 2,      /* Sensor ok, keine Begrenzung           */
    WH_ACTIVE = 3,     /* begrenzt gerade (Front hoch)          */
    WH_TIPPED = 4,     /* umgekippt: Motoren 0                  */
    WH_IMU_LOST = 5    /* Sensor waehrend des Betriebs verloren */
} wheelie_status_t;

typedef struct {
    const wheelie_config_t *cfg;
    bool     have;              /* mindestens eine gueltige Messung       */
    float    angle;             /* gefilterter Winkel ohne Nullpunkt      */
    float    offset;            /* Nullpunkt (Fahrzeug steht waagerecht)  */
    float    pitch;             /* angle - offset, + = Front hoch         */
    float    rate;              /* Drehrate Pitch, Grad/s, + = Front hebt */
    float    gyro_bias;         /* gelernte Nullpunkt-Drift des Kreisels  */
    float    limit;             /* aktuelle Begrenzung vorwaerts, 0..1000 */
    uint32_t bad_ms;            /* Zeit ohne gueltige Messung             */
    bool     tipped;
    wheelie_status_t status;
} wheelie_state_t;

void wheelie_default_config(wheelie_config_t *c);
void wheelie_init(wheelie_state_t *s, const wheelie_config_t *c);

/* imu = NULL, wenn keine gueltige Messung vorliegt.
 * standstill: Fahrzeug steht (zum Nachlernen der Kreisel-Drift).
 * wheel_acc_g: Beschleunigung aus der Raddrehzahl in g (0, wenn unbekannt); wird vom
 *              Beschleunigungssensor abgezogen, damit starkes Anfahren nicht wie Front-hoch aussieht. */
int16_t wheelie_update(wheelie_state_t *s, const wheelie_imu_t *imu, int16_t cmd,
                       bool standstill, float wheel_acc_g, uint16_t dt_ms);

/* Aktuelle Lage als waagerecht speichern. Liefert den neuen Nullpunkt in offset_out.
 * false, wenn noch keine Messung da ist oder das Fahrzeug sich bewegt/dreht. */
bool wheelie_set_level(wheelie_state_t *s, float *offset_out);

/* Gespeicherten Nullpunkt setzen (z. B. nach dem Start aus den Einstellungen). */
void wheelie_set_offset(wheelie_state_t *s, float offset);

const char *wheelie_status_text(wheelie_status_t st);

#ifdef __cplusplus
}
#endif

#endif
