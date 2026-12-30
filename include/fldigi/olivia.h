/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/olivia/olivia.cxx, src/include/olivia.h and
 * src/include/jalocha/pj_mfsk.h (Pawel Jalocha, SP9VRC),
 * FLDigi 4.1.23. */
#ifndef FLDIGI_OLIVIA_H
#define FLDIGI_OLIVIA_H

#ifdef __cplusplus
extern "C" {
#endif

/** Olivia modem configuration. Use
 *  fldi_olivia_default_config for upstream-equivalent
 *  defaults. */
typedef struct {
    int tones; /* Tone count: 4, 8, 16, 32 or 64.
                * Default 8. */
    int bandwidth; /* 125, 250, 500, 1000 or 2000 Hz.
                    * Default 500. */
    double center_hz; /* Receive and transmit center.
                       * Default 1500. */
    int reverse; /* Reverse tones. Default 0. */
    int smargin; /* Sync search margin, at least 1.
                  * Default 8. */
    int sinteg; /* Sync integration length, at least 1.
                 * Default 4. */
    int start_tones; /* Edge tones framing the
                      * transmission. Default 1. */
    int bit8; /* 8-bit escape layer. Default 1. */
    int squelch_open; /* Decode gate open. Default 1. */
    double squelch_value; /* Squelch slider value, used
                           * when the gate is closed.
                           * Default 5. */
    double txlevel_db; /* Transmit level in dB. Default -3. */
} fldi_olivia_config_t;

/** Opaque Olivia modem context. */
typedef struct fldi_olivia fldi_olivia_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_olivia_default_config(fldi_olivia_config_t *cfg);

/** Native sample rate, 8000 Hz. */
int fldi_olivia_native_rate(void);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_olivia_t *fldi_olivia_alloc(const fldi_olivia_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_olivia_free(fldi_olivia_t *m);

/** Apply a new configuration, resetting the modem state.
 *  Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_olivia_apply_config(fldi_olivia_t *m,
    const fldi_olivia_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_olivia_reset_rx(fldi_olivia_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_olivia_rx_feed(fldi_olivia_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_olivia_rx_max_chars(const fldi_olivia_t *m, int n);

/** Flush trailing decoder state as upstream rx_flush does;
 *  raw bytes (no idle filtering) go to out. Returns bytes
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_olivia_rx_flush(fldi_olivia_t *m, char *out, int cap);

/** Worst-case bytes one rx_flush call can emit. */
int fldi_olivia_rx_flush_max_chars(const fldi_olivia_t *m);

/** Start a transmission: edge tones and opening framing.
 *  Returns samples written, -1 on invalid arguments, or -2
 *  when cap truncated the output. Performs no allocation. */
int fldi_olivia_tx_begin(fldi_olivia_t *m, float *out, int cap);

/** Emit one text byte c (0-255); call tx_begin first.
 *  Returns samples written, -1 on invalid arguments, or -2
 *  when cap truncated the output (state still advanced).
 *  Performs no allocation. */
int fldi_olivia_tx_putc(fldi_olivia_t *m, int c, float *out,
    int cap);

/** Emit one idle byte; call tx_begin first. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output (state still advanced). Performs
 *  no allocation. */
int fldi_olivia_tx_idle(fldi_olivia_t *m, float *out, int cap);

/** End a transmission: closing framing, edge tones and
 *  flush; call tx_begin first. Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output. Performs no allocation. */
int fldi_olivia_tx_end(fldi_olivia_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_olivia_tx_begin_span(const fldi_olivia_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_olivia_tx_putc_span(const fldi_olivia_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_olivia_tx_idle_span(const fldi_olivia_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_olivia_tx_end_span(const fldi_olivia_t *m);

#ifdef __cplusplus
}
#endif

#endif
