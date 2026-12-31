/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Remi Chateauneu and Dave Freese, W1HKJ,
 * with contributors.
 * Upstream: src/navtex/navtex.cxx and src/filters/fftfilt.cxx,
 * FLDigi 4.1.23. */
#ifndef FLDIGI_NAVTEX_H
#define FLDIGI_NAVTEX_H

/** NAVTEX variant. All run at 11025 Hz. */
typedef enum {
    FLDI_NAVTEX_NAVTEX,
    FLDI_NAVTEX_SITORB,
    FLDI_NAVTEX_VARIANT_COUNT
} fldi_navtex_variant_t;

/** NAVTEX modem configuration. Use
 *  fldi_navtex_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_navtex_variant_t variant; /* Mode. Default NAVTEX. */
    float center_hz; /* Center frequency. Default 1000. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int reverse; /* Invert receive polarity. Default 0. */
} fldi_navtex_config_t;

/** Opaque NAVTEX modem context. */
typedef struct fldi_navtex fldi_navtex_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_navtex_default_config(fldi_navtex_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_navtex_native_rate(fldi_navtex_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_navtex_t *fldi_navtex_alloc(const fldi_navtex_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_navtex_free(fldi_navtex_t *m);

/** Apply a new configuration, resetting filters and modem
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_navtex_apply_config(fldi_navtex_t *m,
    const fldi_navtex_config_t *cfg);

/** Reset receive state. */
void fldi_navtex_reset_rx(fldi_navtex_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_navtex_rx_feed(fldi_navtex_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_navtex_rx_max_chars(const fldi_navtex_t *m, int n);

/** Start a transmission. Returns samples written, -1 on
 *  invalid arguments, or -2 when cap truncated the output
 *  (state still advanced). Performs no allocation. */
int fldi_navtex_tx_begin(fldi_navtex_t *m, float *out, int cap);

/** Emit one text byte c. Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_navtex_tx_putc(fldi_navtex_t *m, int c, float *out,
    int cap);

/** End a transmission. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_navtex_tx_end(fldi_navtex_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_navtex_tx_begin_span(const fldi_navtex_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_navtex_tx_char_span(const fldi_navtex_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_navtex_tx_end_span(const fldi_navtex_t *m);

#endif
