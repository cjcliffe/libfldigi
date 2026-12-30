/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/cw_rtty/cw.cxx, src/cw_rtty/morse.cxx and
 * src/include/cw.h, src/include/morse.h, FLDigi 4.1.23. */
#ifndef FLDIGI_CW_H
#define FLDIGI_CW_H

/** Accented and punctuation characters enabled in the morse
 *  table. Defaults match upstream. */
typedef struct {
    int a_umlaut;
    int a_aelig;
    int a_ring;
    int c_cedilla;
    int e_grave;
    int e_acute;
    int o_acute;
    int o_umlaut;
    int o_slash;
    int n_tilde;
    int u_umlaut;
    int u_circ;
    int backslash;
    int single_quote;
    int dollar_sign;
    int open_paren;
    int close_paren;
    int colon;
    int semi_colon;
    int underscore;
    int at_symbol;
    int exclamation;
} fldi_cw_table_t;

/** CW modem configuration. Use fldi_cw_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    float samplerate; /* Samples per second. Default 8000. */
    float center_hz; /* Sidetone frequency. Default 1500. */
    double wpm; /* Transmit and nominal receive speed.
                 * Default 18. */
    double farnsworth_wpm; /* Farnsworth spacing speed.
                            * Default 18. */
    int use_farnsworth; /* Lengthen character and word gaps.
                         * Default 0. */
    float bandwidth_hz; /* Receive filter bandwidth.
                         * Default 150. */
    int matched_filter; /* Derive bandwidth from speed.
                         * Default 0. */
    int track; /* Track received speed. Default 1. */
    int attack; /* AGC attack selector 0-2. Default 1. */
    int decay; /* AGC decay selector 0-2. Default 1. */
    double dash2dot; /* Dash to dot ratio. Default 3. */
    double risetime_ms; /* Key edge shaping time. Default 4. */
    int edge_shape; /* 0 Hanning, 1 Blackman. Default 0. */
    double pre_ms; /* Pre-keydown silence. Default 4. */
    double post_ms; /* Post-keydown silence. Default 4. */
    double qsk_risetime_ms; /* QSK edge time; timing only,
                             * no QSK audio is generated.
                             * Default 4. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    const char *prosigns; /* 9 shortcut bytes for the
                           * prosigns, or NULL for
                           * upstream defaults. */
    int prosign_display; /* Decode prosigns as shortcuts.
                         * Default 0. */
    char noise_char; /* Marks invalid decodes: '*', '_',
                      * ' ', or 0 for none. Default '*'. */
    int use_som; /* Nearest-neighbor element decoding.
                  * Default 0. */
    int squelch_open; /* Decode gate; upstream derives this
                       * from a signal metric. Default 1. */
    fldi_cw_table_t table; /* Morse table enables. */
} fldi_cw_config_t;

/** Opaque CW modem context. */
typedef struct fldi_cw fldi_cw_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_cw_default_config(fldi_cw_config_t *cfg);

/** Fill the table enables with upstream defaults. */
void fldi_cw_default_table(fldi_cw_table_t *table);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_cw_t *fldi_cw_alloc(const fldi_cw_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_cw_free(fldi_cw_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_cw_apply_config(fldi_cw_t *m, const fldi_cw_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_cw_reset_rx(fldi_cw_t *m);

/** Feed n real samples; decoded bytes go to out (multi-byte
 *  characters arrive as consecutive bytes). Returns bytes
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_cw_rx_feed(fldi_cw_t *m, const float *samples, int n,
    char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_cw_rx_max_chars(const fldi_cw_t *m, int n);

/** Open or close the decode/squelch gate. */
void fldi_cw_set_squelch_open(fldi_cw_t *m, int open);

/** Current tracked receive speed in WPM. */
int fldi_cw_receive_wpm(const fldi_cw_t *m);

/** Start a transmission. Emits nothing itself. */
void fldi_cw_tx_begin(fldi_cw_t *m);

/** Emit one text byte c (0-255); bytes above 0x7F accumulate
 *  into multi-byte table characters. Unmapped input emits
 *  nothing. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_cw_tx_putc(fldi_cw_t *m, int c, float *out, int cap);

/** End a transmission. Emits nothing. Returns 0, or -1 on
 *  invalid arguments. */
int fldi_cw_tx_end(fldi_cw_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_cw_tx_char_span(const fldi_cw_t *m);

#endif
