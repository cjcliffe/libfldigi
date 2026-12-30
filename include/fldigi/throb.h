/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/throb/throb.cxx, src/filters/filters.cxx and
 * src/filters/fftfilt.cxx, FLDigi 4.1.23. */
#ifndef FLDIGI_THROB_H
#define FLDIGI_THROB_H

/** THROB variant. All run at 8000 Hz. */
typedef enum {
    FLDI_THROB_T1,
    FLDI_THROB_T2,
    FLDI_THROB_T4,
    FLDI_THROB_TX1,
    FLDI_THROB_TX2,
    FLDI_THROB_TX4,
    FLDI_THROB_VARIANT_COUNT
} fldi_throb_variant_t;

/** THROB modem configuration. Use
 *  fldi_throb_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_throb_variant_t variant; /* Mode. Default T4. */
    float center_hz; /* Receive and transmit center.
                      * Default 1500. */
    int reverse; /* Reverse sideband. Default 0. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int rx_lowercase; /* Lowercase decoded text. Default 0. */
    int squelch_on; /* Gate decoded output on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor when gated.
                           * Default 5. */
    int afc_on; /* Frequency tracking. Default 1. */
} fldi_throb_config_t;

/** Opaque THROB modem context. */
typedef struct fldi_throb fldi_throb_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_throb_default_config(fldi_throb_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_throb_native_rate(fldi_throb_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_throb_t *fldi_throb_alloc(const fldi_throb_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_throb_free(fldi_throb_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_throb_apply_config(fldi_throb_t *m,
    const fldi_throb_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_throb_reset_rx(fldi_throb_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_throb_rx_feed(fldi_throb_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_throb_rx_max_chars(const fldi_throb_t *m, int n);

/** Start a transmission: preamble tones. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_throb_tx_begin(fldi_throb_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_throb_tx_putc(fldi_throb_t *m, int c, float *out,
    int cap);

/** Emit one idle slot. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_throb_tx_idle(fldi_throb_t *m, float *out, int cap);

/** End a transmission: postamble. Returns samples written,
 *  -1 on invalid arguments, or -2 when cap truncated the
 *  output. Performs no allocation. */
int fldi_throb_tx_end(fldi_throb_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_throb_tx_begin_span(const fldi_throb_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_throb_tx_char_span(const fldi_throb_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_throb_tx_idle_span(const fldi_throb_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_throb_tx_end_span(const fldi_throb_t *m);

#endif
