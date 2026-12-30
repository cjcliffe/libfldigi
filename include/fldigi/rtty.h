/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/cw_rtty/rtty.cxx and src/include/rtty.h, FLDigi 4.1.23. */
#ifndef FLDIGI_RTTY_H
#define FLDIGI_RTTY_H

/** Parity selector. NONE is forced when bits == 5. */
typedef enum {
    FLDI_RTTY_PARITY_NONE = 0,
    FLDI_RTTY_PARITY_EVEN = 1,
    FLDI_RTTY_PARITY_ODD = 2,
    FLDI_RTTY_PARITY_ZERO = 3,
    FLDI_RTTY_PARITY_ONE = 4
} fldi_rtty_parity_t;

/** RTTY modem configuration. Use fldi_rtty_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    float samplerate; /* Samples per second. Default 8000. */
    float center_hz; /* Mark/space midpoint. Default 1500. */
    float baud; /* Symbol rate. Default 45. */
    float shift_hz; /* Mark/space separation. Default 170. */
    int bits; /* Data bits: 5, 7, or 8. Default 5. */
    fldi_rtty_parity_t parity; /* Default NONE. */
    float stop_bits; /* 1, 1.5, or 2. Default 1.5. */
    int reverse; /* Swap mark and space. Default 0. */
    int filter_len; /* Baseband filter length, even >= 4; 0 selects
                     * the baud table default. Default 0. */
    int cwi; /* 0 decodes both tones, 1 mark only, 2 space
              * only. Default 0. */
    int afc_enabled; /* Track frequency error. Default 1. */
    int afc_speed; /* 0 slow, 1 normal, 2 fast. Default 1. */
    float afc_lo_hz; /* AFC clamp low edge. Default 0. */
    float afc_hi_hz; /* AFC clamp high edge. Default 3000. */
    int squelch_open; /* Decode gate; upstream derives this from
                       * waterfall power. Default 1 (open). */
    int rx_lowercase; /* Lowercase decoded text. Default 0. */
    int shaped_tx; /* Raised-cosine shaped transmit. Default 1. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int preamble_ltrs; /* LTRS chars at transmission start.
                        * Default 2. */
    int autocrlf; /* Wrap long lines. Default 1. */
    int autocrlf_count; /* Wrap column. Default 72. */
    int crcrlf; /* Send CR CR LF for line ends. Default 0. */
    int uos_tx; /* Unshift on space (TX). Default 1. */
    int uos_rx; /* Unshift on space (RX). Default 1. */
} fldi_rtty_config_t;

/** Opaque RTTY modem context. */
typedef struct fldi_rtty fldi_rtty_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_rtty_default_config(fldi_rtty_config_t *cfg);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_rtty_t *fldi_rtty_alloc(const fldi_rtty_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_rtty_free(fldi_rtty_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state as upstream restart does. Returns 0, or -1 on invalid
 *  configuration (state unchanged). */
int fldi_rtty_apply_config(fldi_rtty_t *m, const fldi_rtty_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_rtty_reset_rx(fldi_rtty_t *m);

/** Feed n real samples; decoded chars go to out. Returns chars
 *  written, -1 on invalid arguments, or -2 when cap truncated
 *  the output. Performs no allocation. */
int fldi_rtty_rx_feed(fldi_rtty_t *m, const float *samples, int n,
    char *out, int cap);

/** Worst-case chars one rx_feed call of n samples can emit. */
int fldi_rtty_rx_max_chars(const fldi_rtty_t *m, int n);

/** Open or close the decode/squelch gate. */
void fldi_rtty_set_squelch_open(fldi_rtty_t *m, int open);

/** Enable or disable AFC tracking. */
void fldi_rtty_set_afc(fldi_rtty_t *m, int enabled);

/** Swap mark and space. */
void fldi_rtty_set_reverse(fldi_rtty_t *m, int reverse);

/** Retune the mark/space midpoint in Hz, clamped to the AFC
 *  window. Transmit follows receive, as upstream. */
void fldi_rtty_set_center(fldi_rtty_t *m, float hz);

/** Current mark/space midpoint in Hz. */
float fldi_rtty_center(const fldi_rtty_t *m);

/** Latest AFC frequency error estimate in Hz. */
float fldi_rtty_freqerr(const fldi_rtty_t *m);

/** Start a transmission; the next emit call sends the preamble
 *  first. Emits nothing itself. */
void fldi_rtty_tx_begin(fldi_rtty_t *m);

/** Emit one text char c (0-255). Returns samples written, -1 on
 *  invalid arguments, or -2 when cap truncated the output
 *  (state still advanced). Performs no allocation. */
int fldi_rtty_tx_putc(fldi_rtty_t *m, int c, float *out, int cap);

/** Emit one idle char. Same returns as tx_putc. */
int fldi_rtty_tx_idle(fldi_rtty_t *m, float *out, int cap);

/** Emit the end-of-transmission trailer and flush. Same
 *  returns as tx_putc. */
int fldi_rtty_tx_end(fldi_rtty_t *m, float *out, int cap);

/** Worst-case samples the preamble on the next emit call needs. */
int fldi_rtty_tx_begin_span(const fldi_rtty_t *m);

/** Worst-case samples one tx_putc or tx_idle call needs,
 *  excluding any pending preamble. */
int fldi_rtty_tx_char_span(const fldi_rtty_t *m);

/** Worst-case samples one tx_end call needs, excluding any
 *  pending preamble. */
int fldi_rtty_tx_end_span(const fldi_rtty_t *m);

#endif
