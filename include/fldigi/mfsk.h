/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FLDIGI_MFSK_H
#define FLDIGI_MFSK_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FLDI_MFSK4 = 0,
    FLDI_MFSK8,
    FLDI_MFSK11,
    FLDI_MFSK16,
    FLDI_MFSK22,
    FLDI_MFSK31,
    FLDI_MFSK32,
    FLDI_MFSK64,
    FLDI_MFSK128,
    FLDI_MFSK64L,
    FLDI_MFSK128L
} fldi_mfsk_mode_t;

typedef struct fldi_mfsk_config {
    fldi_mfsk_mode_t mode;
    double center_hz;
    int reverse;
    int afc;
    int squelch_open;
    double squelch_value;
    double txlevel_db;
} fldi_mfsk_config_t;

typedef struct fldi_mfsk fldi_mfsk_t;

void fldi_mfsk_default_config(fldi_mfsk_config_t *cfg);
int fldi_mfsk_native_rate(fldi_mfsk_mode_t mode);
fldi_mfsk_t *fldi_mfsk_alloc(const fldi_mfsk_config_t *cfg);
void fldi_mfsk_free(fldi_mfsk_t *m);
int fldi_mfsk_apply_config(fldi_mfsk_t *m, const fldi_mfsk_config_t *cfg);
void fldi_mfsk_reset_rx(fldi_mfsk_t *m);

/* Decodes n samples, writes at most cap bytes, returns the byte
 * count, -1 on bad arguments, or -2 when out overflows. */
int fldi_mfsk_rx_feed(fldi_mfsk_t *m, const float *samples, int n,
    char *out, int cap);
int fldi_mfsk_rx_max_chars(const fldi_mfsk_t *m, int n);

/* Transmit framing. Each call but tx_putc drives a fixed block;
 * returns samples written, -1 on bad arguments, or -2 when out
 * overflows. */
int fldi_mfsk_tx_begin(fldi_mfsk_t *m, float *out, int cap);
int fldi_mfsk_tx_putc(fldi_mfsk_t *m, unsigned char c, float *out,
    int cap);
int fldi_mfsk_tx_idle(fldi_mfsk_t *m, float *out, int cap);
int fldi_mfsk_tx_end(fldi_mfsk_t *m, float *out, int cap);
int fldi_mfsk_tx_begin_span(const fldi_mfsk_t *m);
int fldi_mfsk_tx_putc_span(const fldi_mfsk_t *m);
int fldi_mfsk_tx_idle_span(const fldi_mfsk_t *m);
int fldi_mfsk_tx_end_span(const fldi_mfsk_t *m);

#ifdef __cplusplus
}
#endif

#endif
