/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/fsq/fsq.cxx, src/fsq/fsq_varicode.cxx and
 * src/filters/filters.cxx, FLDigi 4.1.23. */
#ifndef FLDIGI_FSQ_H
#define FLDIGI_FSQ_H

/** FSQ speed variant in tenths of a baud. All run at 12000 Hz. */
typedef enum {
    FLDI_FSQ_15,
    FLDI_FSQ_20,
    FLDI_FSQ_30,
    FLDI_FSQ_45,
    FLDI_FSQ_60,
    FLDI_FSQ_VARIANT_COUNT
} fldi_fsq_variant_t;

/** Longest callsign the configuration holds, not counting the
 *  terminator. */
#define FLDI_FSQ_CALLSIGN_MAX 23

/** FSQ modem configuration. Use
 *  fldi_fsq_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_fsq_variant_t variant; /* Speed. Default 4.5 baud. */
    float center_hz; /* Receive center. Transmit is fixed
                      * at 1500 Hz. Default 1500. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int squelch_on; /* Gate decoded output on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor. Default 5. */
    int directed; /* Directed framing with callsign CRC.
                   * Default 0. */
    char callsign[FLDI_FSQ_CALLSIGN_MAX + 1]; /* Station
                   * callsign sent in the header. Default "". */
} fldi_fsq_config_t;

/** Opaque FSQ modem context. */
typedef struct fldi_fsq fldi_fsq_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_fsq_default_config(fldi_fsq_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_fsq_native_rate(fldi_fsq_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_fsq_t *fldi_fsq_alloc(const fldi_fsq_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_fsq_free(fldi_fsq_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_fsq_apply_config(fldi_fsq_t *m,
    const fldi_fsq_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_fsq_reset_rx(fldi_fsq_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_fsq_rx_feed(fldi_fsq_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_fsq_rx_max_chars(const fldi_fsq_t *m, int n);

/** Start a transmission: header. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_fsq_tx_begin(fldi_fsq_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_fsq_tx_putc(fldi_fsq_t *m, int c, float *out,
    int cap);

/** Emit one idle slot. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_fsq_tx_idle(fldi_fsq_t *m, float *out, int cap);

/** End a transmission: trailer and flush. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_fsq_tx_end(fldi_fsq_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_fsq_tx_begin_span(const fldi_fsq_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_fsq_tx_char_span(const fldi_fsq_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_fsq_tx_idle_span(const fldi_fsq_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_fsq_tx_end_span(const fldi_fsq_t *m);

#endif
