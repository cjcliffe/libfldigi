/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/ifkp/ifkp.cxx, src/ifkp/ifkp_varicode.cxx and
 * src/filters/filters.cxx, FLDigi 4.1.23. */
#ifndef FLDIGI_IFKP_H
#define FLDIGI_IFKP_H

/** IFKP baud variant. All run at 16000 Hz. */
typedef enum {
    FLDI_IFKP_BAUD05,
    FLDI_IFKP_BAUD10,
    FLDI_IFKP_BAUD20,
    FLDI_IFKP_VARIANT_COUNT
} fldi_ifkp_variant_t;

/** IFKP modem configuration. Use
 *  fldi_ifkp_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_ifkp_variant_t variant; /* Baud rate. Default 1.0. */
    float center_hz; /* Receive and transmit center.
                      * Default 1500. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int squelch_on; /* Gate decoded output on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor. Default 5. */
} fldi_ifkp_config_t;

/** Opaque IFKP modem context. */
typedef struct fldi_ifkp fldi_ifkp_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_ifkp_default_config(fldi_ifkp_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_ifkp_native_rate(fldi_ifkp_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_ifkp_t *fldi_ifkp_alloc(const fldi_ifkp_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_ifkp_free(fldi_ifkp_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_ifkp_apply_config(fldi_ifkp_t *m,
    const fldi_ifkp_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_ifkp_reset_rx(fldi_ifkp_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_ifkp_rx_feed(fldi_ifkp_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_ifkp_rx_max_chars(const fldi_ifkp_t *m, int n);

/** Start a transmission: idles. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_ifkp_tx_begin(fldi_ifkp_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_ifkp_tx_putc(fldi_ifkp_t *m, int c, float *out,
    int cap);

/** Emit one idle slot. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_ifkp_tx_idle(fldi_ifkp_t *m, float *out, int cap);

/** End a transmission: postamble idle. Returns samples written,
 *  -1 on invalid arguments, or -2 when cap truncated the
 *  output. Performs no allocation. */
int fldi_ifkp_tx_end(fldi_ifkp_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_ifkp_tx_begin_span(const fldi_ifkp_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_ifkp_tx_char_span(const fldi_ifkp_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_ifkp_tx_idle_span(const fldi_ifkp_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_ifkp_tx_end_span(const fldi_ifkp_t *m);

#endif
