/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, John Douyere, VK2ETA,
 * and John Phelps, KL4YFD, with contributors.
 * Upstream: src/thor/thor.cxx, src/thor/thorvaricode.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx and src/mfsk/interleave.cxx, FLDigi 4.1.23.
 * MFSK varicode by Nino Porcelli, IZ8BLY. Viterbi decoder and
 * interleaver adapted from gmfsk by Tomi Manninen, OH2BNS. */
#ifndef FLDIGI_THOR_H
#define FLDIGI_THOR_H

/** THOR speed. The native sample rate follows the speed:
 *  Micro and 4/8/16/25x4/50x1/50x2/100 run at 8000 Hz, the
 *  rest at 11025 Hz. */
typedef enum {
    FLDI_THOR_MICRO,
    FLDI_THOR_4,
    FLDI_THOR_5,
    FLDI_THOR_8,
    FLDI_THOR_11,
    FLDI_THOR_16,
    FLDI_THOR_22,
    FLDI_THOR_25X4,
    FLDI_THOR_50X1,
    FLDI_THOR_50X2,
    FLDI_THOR_100
} fldi_thor_mode_t;

/** THOR modem configuration. Use
 *  fldi_thor_default_config for upstream-equivalent
 *  defaults. */
typedef struct {
    fldi_thor_mode_t mode; /* Speed. Default 16. */
    float center_hz; /* Receive and transmit center.
                      * Default 1500. */
    int reverse; /* Reverse tones. Default 0. */
    int slowcpu; /* Reduced decode paths. Default 1. */
    int filter; /* Bandpass filter before decoding.
                 * Default 1. */
    double filter_bw; /* Filter bandwidth factor.
                       * Default 2. */
    double cwi; /* CWI blanker threshold. Default 0. */
    int soft_symbols; /* Soft-symbol decoding. Default 1. */
    int soft_bits; /* Soft-bit decoding. Default 1. */
    int preamble; /* Detect the preamble and flush the
                   * receive pipeline. Default 1. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    const char *secondary_text; /* Idle-time text, or NULL
                                 * for the default. */
    int squelch_on; /* Gate decoded output on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor when gated.
                           * Default 5. */
} fldi_thor_config_t;

/** Opaque THOR modem context. */
typedef struct fldi_thor fldi_thor_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_thor_default_config(fldi_thor_config_t *cfg);

/** Native sample rate of a speed, or -1 when invalid. */
int fldi_thor_native_rate(fldi_thor_mode_t mode);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_thor_t *fldi_thor_alloc(const fldi_thor_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_thor_free(fldi_thor_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_thor_apply_config(fldi_thor_t *m,
    const fldi_thor_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_thor_reset_rx(fldi_thor_t *m);

/** Feed n real samples at the native rate; decoded primary
 *  bytes go to out and secondary bytes to sec. When sec_cap
 *  is 0 the secondary stream is discarded and sec and sec_n
 *  may be NULL; otherwise both must be non-NULL and *sec_n
 *  reports the secondary byte count. Returns primary bytes
 *  written, -1 on invalid arguments, or -2 when cap or
 *  sec_cap truncated the output. Performs no allocation. */
int fldi_thor_rx_feed(fldi_thor_t *m, const float *samples,
    int n, char *out, int cap, char *sec, int sec_cap, int *sec_n);

/** Worst-case bytes each receive stream of one rx_feed call
 *  of n samples can emit. */
int fldi_thor_rx_max_chars(const fldi_thor_t *m, int n);

/** Start a transmission: preamble and opening framing.
 *  Returns samples written, -1 on invalid arguments, or -2
 *  when cap truncated the output. Performs no allocation. */
int fldi_thor_tx_begin(fldi_thor_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_thor_tx_putc(fldi_thor_t *m, int c, float *out,
    int cap);

/** Emit one secondary-text byte for an idle slot. Returns
 *  samples written, -1 on invalid arguments, or -2 when
 *  cap truncated the output (state still advanced).
 *  Performs no allocation. */
int fldi_thor_tx_idle(fldi_thor_t *m, float *out, int cap);

/** End a transmission: closing framing and flush. Returns
 *  samples written, -1 on invalid arguments, or -2 when
 *  cap truncated the output. Performs no allocation. */
int fldi_thor_tx_end(fldi_thor_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_thor_tx_begin_span(const fldi_thor_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_thor_tx_char_span(const fldi_thor_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_thor_tx_idle_span(const fldi_thor_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_thor_tx_end_span(const fldi_thor_t *m);

#endif
