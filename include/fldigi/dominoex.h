/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/dominoex/dominoex.cxx, src/dominoex/dominovar.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx and src/mfsk/interleave.cxx, FLDigi 4.1.23.
 * DominoEX varicode adapted from gmfsk by Tomi Manninen, OH2BNS. */
#ifndef FLDIGI_DOMINOEX_H
#define FLDIGI_DOMINOEX_H

/** DominoEX speed. The native sample rate follows the speed:
 *  Micro and 4/8/16 run at 8000 Hz, the rest at 11025 Hz. */
typedef enum {
    FLDI_DOMINOEX_MICRO,
    FLDI_DOMINOEX_4,
    FLDI_DOMINOEX_5,
    FLDI_DOMINOEX_8,
    FLDI_DOMINOEX_11,
    FLDI_DOMINOEX_16,
    FLDI_DOMINOEX_22,
    FLDI_DOMINOEX_44,
    FLDI_DOMINOEX_88
} fldi_dominoex_mode_t;

/** DominoEX modem configuration. Use
 *  fldi_dominoex_default_config for upstream-equivalent
 *  defaults. */
typedef struct {
    fldi_dominoex_mode_t mode; /* Speed. Default 11. */
    float center_hz; /* Receive and transmit center.
                      * Default 1500. */
    int reverse; /* Reverse tones. Default 0. */
    int fec; /* MultiPSK-compatible FEC. Default 0. */
    int filter; /* Bandpass filter before decoding.
                 * Default 1. */
    double filter_bw; /* Filter bandwidth factor.
                       * Default 2. */
    double cwi; /* CWI blanker threshold. Default 0. */
    int slowcpu; /* Reduced decode paths. Default 0. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    const char *secondary_text; /* Idle-time text, or NULL
                                 * for the default. */
    int squelch_open; /* Decode gate; upstream derives this
                       * from a signal metric. Default 1. */
} fldi_dominoex_config_t;

/** Opaque DominoEX modem context. */
typedef struct fldi_dominoex fldi_dominoex_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_dominoex_default_config(fldi_dominoex_config_t *cfg);

/** Native sample rate of a speed, or -1 when invalid. */
int fldi_dominoex_native_rate(fldi_dominoex_mode_t mode);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_dominoex_t *fldi_dominoex_alloc(const fldi_dominoex_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_dominoex_free(fldi_dominoex_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_dominoex_apply_config(fldi_dominoex_t *m,
    const fldi_dominoex_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_dominoex_reset_rx(fldi_dominoex_t *m);

/** Feed n real samples at the native rate; decoded primary
 *  bytes go to out and secondary bytes to sec. When sec_cap
 *  is 0 the secondary stream is discarded and sec and sec_n
 *  may be NULL; otherwise both must be non-NULL and *sec_n
 *  reports the secondary byte count. Returns primary bytes
 *  written, -1 on invalid arguments, or -2 when cap or
 *  sec_cap truncated the output. Performs no allocation. */
int fldi_dominoex_rx_feed(fldi_dominoex_t *m, const float *samples,
    int n, char *out, int cap, char *sec, int sec_cap, int *sec_n);

/** Worst-case bytes each receive stream of one rx_feed call
 *  of n samples can emit. */
int fldi_dominoex_rx_max_chars(const fldi_dominoex_t *m, int n);

/** Start a transmission: preamble and opening framing.
 *  Returns samples written, -1 on invalid arguments, or -2
 *  when cap truncated the output. Performs no allocation. */
int fldi_dominoex_tx_begin(fldi_dominoex_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_dominoex_tx_putc(fldi_dominoex_t *m, int c, float *out,
    int cap);

/** Emit one secondary-text byte for an idle slot. Returns
 *  samples written, -1 on invalid arguments, or -2 when
 *  cap truncated the output (state still advanced).
 *  Performs no allocation. */
int fldi_dominoex_tx_idle(fldi_dominoex_t *m, float *out, int cap);

/** End a transmission: closing framing and flush. Returns
 *  samples written, -1 on invalid arguments, or -2 when
 *  cap truncated the output. Performs no allocation. */
int fldi_dominoex_tx_end(fldi_dominoex_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_dominoex_tx_begin_span(const fldi_dominoex_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_dominoex_tx_char_span(const fldi_dominoex_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_dominoex_tx_idle_span(const fldi_dominoex_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_dominoex_tx_end_span(const fldi_dominoex_t *m);

#endif
