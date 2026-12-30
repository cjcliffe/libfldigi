/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/feld/feld.cxx, src/feld/feldfonts.cxx,
 * src/filters/filters.cxx and src/filters/fftfilt.cxx,
 * FLDigi 4.1.23. */
#ifndef FLDIGI_FELD_H
#define FLDIGI_FELD_H

/** Feldhell variant. All run at 8000 Hz. */
typedef enum {
    FLDI_FELD_FH,
    FLDI_FELD_SH,
    FLDI_FELD_X5,
    FLDI_FELD_X9,
    FLDI_FELD_FSKH245,
    FLDI_FELD_FSKH105,
    FLDI_FELD_H80,
    FLDI_FELD_VARIANT_COUNT
} fldi_feld_variant_t;

/** Number of transmit raster fonts. */
#define FLDI_FELD_FONT_COUNT 15

/** Feldhell modem configuration. Use
 *  fldi_feld_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_feld_variant_t variant; /* Mode. Default FH. */
    float center_hz; /* Receive center. Default 1500. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int squelch_on; /* Gate decoded columns on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor. Default 5. */
    int reverse; /* Frequency-shift modes only; mirror
                  * the tone shift and video. Default 0. */
    int font; /* Transmit raster font, 0 to 14.
               * Default 4. */
    int xmt_width; /* Transmit column repeats. Default 1. */
    int xmt_idle_dots; /* Send dots when idle instead of
                        * blank columns. Default 0. */
    int pulse_shape; /* Keying envelope 0 to 3 (slow to
                      * hard). Default 1. */
    int rcv_width; /* Receive column repeats, 1 to 4.
                    * Default 2. */
    int rcv_height; /* Receive column length in pixels.
                     * Default 20. */
    int blackboard; /* Reverse receive video. Default 0. */
    int agc_speed; /* Receive AGC decay 1 to 3 (slow to
                    * fast). Default 2. */
} fldi_feld_config_t;

/** Opaque Feldhell modem context. */
typedef struct fldi_feld fldi_feld_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_feld_default_config(fldi_feld_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_feld_native_rate(fldi_feld_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_feld_t *fldi_feld_alloc(const fldi_feld_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_feld_free(fldi_feld_t *m);

/** Apply a new configuration, resetting filters and modem
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_feld_apply_config(fldi_feld_t *m,
    const fldi_feld_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_feld_reset_rx(fldi_feld_t *m);

/** Feed n real samples at the native rate; decoded grayscale
 *  pixels (0-255) go to out. Returns bytes written, -1 on
 *  invalid arguments, or -2 when cap truncated the output.
 *  Performs no allocation. */
int fldi_feld_rx_feed(fldi_feld_t *m, const float *samples,
    int n, unsigned char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_feld_rx_max_chars(const fldi_feld_t *m, int n);

/** Start a transmission: preamble dots. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_feld_tx_begin(fldi_feld_t *m, float *out, int cap);

/** Emit one text byte c. Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_feld_tx_putc(fldi_feld_t *m, int c, float *out,
    int cap);

/** Emit one idle slot. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_feld_tx_idle(fldi_feld_t *m, float *out, int cap);

/** End a transmission: postamble and space. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_feld_tx_end(fldi_feld_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_feld_tx_begin_span(const fldi_feld_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_feld_tx_char_span(const fldi_feld_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_feld_tx_idle_span(const fldi_feld_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_feld_tx_end_span(const fldi_feld_t *m);

#endif
