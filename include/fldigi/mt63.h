/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Pawel Jalocha, SP9VRC, and Dave Freese,
 * W1HKJ, with contributors.
 * Upstream: src/mt63/mt63.cxx, src/mt63/mt63base.cxx and the
 * MT63 subset of src/mt63/dsp.cxx, FLDigi 4.1.23. */
#ifndef FLDIGI_MT63_H
#define FLDIGI_MT63_H

/** MT63 variant. All run at 8000 Hz. */
typedef enum {
    FLDI_MT63_500S,
    FLDI_MT63_500L,
    FLDI_MT63_1000S,
    FLDI_MT63_1000L,
    FLDI_MT63_2000S,
    FLDI_MT63_2000L,
    FLDI_MT63_VARIANT_COUNT
} fldi_mt63_variant_t;

/** MT63 modem configuration. Use
 *  fldi_mt63_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    fldi_mt63_variant_t variant; /* Mode. Default 1000S. */
    float center_hz; /* Center frequency. Default 1500. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int eight_bit; /* Escape bytes above 127. Default 1. */
    int long_integral; /* 32-symbol receive integration
                        * instead of 16. Default 0. */
    int use_tones; /* Send tuning tones first. Default 1. */
    int two_tones; /* Send both tuning tones. Default 1. */
    int tone_duration; /* Tuning tone seconds. Default 4. */
    int squelch_open; /* Decode gate. Default 1 (open). */
    float squelch_level; /* Gate threshold on the FEC
                          * signal-to-noise ratio.
                          * Default 5. */
} fldi_mt63_config_t;

/** Opaque MT63 modem context. */
typedef struct fldi_mt63 fldi_mt63_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_mt63_default_config(fldi_mt63_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_mt63_native_rate(fldi_mt63_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_mt63_t *fldi_mt63_alloc(const fldi_mt63_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_mt63_free(fldi_mt63_t *m);

/** Apply a new configuration, resetting filters and modem
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_mt63_apply_config(fldi_mt63_t *m,
    const fldi_mt63_config_t *cfg);

/** Reset receive state. */
void fldi_mt63_reset_rx(fldi_mt63_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_mt63_rx_feed(fldi_mt63_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_mt63_rx_max_chars(const fldi_mt63_t *m, int n);

/** Drain trailing decoder output by feeding silence until
 *  the synchronizer unlocks. Returns bytes written, -1 on
 *  invalid arguments, or -2 when cap truncated the output.
 *  Performs no allocation. */
int fldi_mt63_rx_flush(fldi_mt63_t *m, char *out, int cap);

/** Start a transmission. Returns samples written, -1 on
 *  invalid arguments, or -2 when cap truncated the output
 *  (state still advanced). Performs no allocation. */
int fldi_mt63_tx_begin(fldi_mt63_t *m, float *out, int cap);

/** Emit one text byte c. Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_mt63_tx_putc(fldi_mt63_t *m, int c, float *out,
    int cap);

/** End a transmission. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_mt63_tx_end(fldi_mt63_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_mt63_tx_begin_span(const fldi_mt63_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_mt63_tx_char_span(const fldi_mt63_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_mt63_tx_end_span(const fldi_mt63_t *m);

#endif
