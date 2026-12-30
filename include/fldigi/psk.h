/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/psk/psk.cxx, src/psk/pskcoeff.cxx,
 * src/psk/pskvaricode.cxx, src/mfsk/mfskvaricode.cxx,
 * src/filters/filters.cxx, src/filters/viterbi.cxx and
 * src/mfsk/interleave.cxx, FLDigi 4.1.23.
 * MFSK varicode by Nino Porcelli, IZ8BLY; PSK varicode adapted
 * from the gmfsk distribution. Viterbi decoder and interleaver
 * adapted from gmfsk by Tomi Manninen, OH2BNS. */
#ifndef FLDIGI_PSK_H
#define FLDIGI_PSK_H

/** PSK variant. Single-carrier BPSK, QPSK, 8PSK and PSKR
 *  modes run at 8000 Hz except the 8PSK modes, which run at
 *  16000 Hz; all OFDM and multi-carrier modes run at their
 *  upstream rate (8000 Hz except OFDM at 16000 Hz). */
typedef enum {
    FLDI_PSK_PSK31,
    FLDI_PSK_PSK63,
    FLDI_PSK_PSK63F,
    FLDI_PSK_PSK125,
    FLDI_PSK_PSK250,
    FLDI_PSK_PSK500,
    FLDI_PSK_PSK1000,
    FLDI_PSK_QPSK31,
    FLDI_PSK_QPSK63,
    FLDI_PSK_QPSK125,
    FLDI_PSK_QPSK250,
    FLDI_PSK_QPSK500,
    FLDI_PSK_8PSK125,
    FLDI_PSK_8PSK250,
    FLDI_PSK_8PSK500,
    FLDI_PSK_8PSK1000,
    FLDI_PSK_8PSK125FL,
    FLDI_PSK_8PSK250FL,
    FLDI_PSK_8PSK125F,
    FLDI_PSK_8PSK250F,
    FLDI_PSK_8PSK500F,
    FLDI_PSK_8PSK1000F,
    FLDI_PSK_8PSK1200F,
    FLDI_PSK_OFDM_500F,
    FLDI_PSK_OFDM_750F,
    FLDI_PSK_OFDM_2000F,
    FLDI_PSK_OFDM_2000,
    FLDI_PSK_OFDM_3500,
    FLDI_PSK_PSK125R,
    FLDI_PSK_PSK250R,
    FLDI_PSK_PSK500R,
    FLDI_PSK_PSK1000R,
    FLDI_PSK_4X_PSK63R,
    FLDI_PSK_5X_PSK63R,
    FLDI_PSK_10X_PSK63R,
    FLDI_PSK_20X_PSK63R,
    FLDI_PSK_32X_PSK63R,
    FLDI_PSK_4X_PSK125R,
    FLDI_PSK_5X_PSK125R,
    FLDI_PSK_10X_PSK125R,
    FLDI_PSK_12X_PSK125,
    FLDI_PSK_12X_PSK125R,
    FLDI_PSK_16X_PSK125R,
    FLDI_PSK_2X_PSK250R,
    FLDI_PSK_3X_PSK250R,
    FLDI_PSK_5X_PSK250R,
    FLDI_PSK_6X_PSK250,
    FLDI_PSK_6X_PSK250R,
    FLDI_PSK_7X_PSK250R,
    FLDI_PSK_2X_PSK500,
    FLDI_PSK_4X_PSK500,
    FLDI_PSK_2X_PSK500R,
    FLDI_PSK_3X_PSK500R,
    FLDI_PSK_4X_PSK500R,
    FLDI_PSK_2X_PSK800,
    FLDI_PSK_2X_PSK800R,
    FLDI_PSK_2X_PSK1000,
    FLDI_PSK_2X_PSK1000R,
    FLDI_PSK_VARIANT_COUNT
} fldi_psk_variant_t;

/** PSK modem configuration. Use
 *  fldi_psk_default_config for upstream-equivalent
 *  defaults. */
typedef struct {
    fldi_psk_variant_t variant; /* Mode. Default PSK31. */
    float center_hz; /* Receive and transmit center.
                      * Default 1500. OFDM modes use
                      * fixed upstream centers. */
    int reverse; /* Reverse sideband. Default 0. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    int squelch_on; /* Gate decoded output on the signal
                     * metric. Default 0. */
    double squelch_level; /* Metric floor when gated.
                           * Default 50. */
    int afc_on; /* Frequency tracking. Default 1. */
} fldi_psk_config_t;

/** Opaque PSK modem context. */
typedef struct fldi_psk fldi_psk_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_psk_default_config(fldi_psk_config_t *cfg);

/** Native sample rate of a variant, or -1 when invalid. */
int fldi_psk_native_rate(fldi_psk_variant_t variant);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_psk_t *fldi_psk_alloc(const fldi_psk_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_psk_free(fldi_psk_t *m);

/** Apply a new configuration, resetting filters and demodulator
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_psk_apply_config(fldi_psk_t *m,
    const fldi_psk_config_t *cfg);

/** Reset receive state as upstream rx_init does. */
void fldi_psk_reset_rx(fldi_psk_t *m);

/** Feed n real samples at the native rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_psk_rx_feed(fldi_psk_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_psk_rx_max_chars(const fldi_psk_t *m, int n);

/** Start a transmission: preamble tones. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_psk_tx_begin(fldi_psk_t *m, float *out, int cap);

/** Emit one text byte c (0-255). Returns samples written, -1
 *  on invalid arguments, or -2 when cap truncated the
 *  output (state still advanced). Performs no allocation. */
int fldi_psk_tx_putc(fldi_psk_t *m, int c, float *out,
    int cap);

/** Emit one idle slot. Returns samples written, -1 on invalid
 *  arguments, or -2 when cap truncated the output (state
 *  still advanced). Performs no allocation. */
int fldi_psk_tx_idle(fldi_psk_t *m, float *out, int cap);

/** End a transmission: postamble and flush. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output. Performs no allocation. */
int fldi_psk_tx_end(fldi_psk_t *m, float *out, int cap);

/** Worst-case samples one tx_begin call needs. */
int fldi_psk_tx_begin_span(const fldi_psk_t *m);

/** Worst-case samples one tx_putc call needs. */
int fldi_psk_tx_char_span(const fldi_psk_t *m);

/** Worst-case samples one tx_idle call needs. */
int fldi_psk_tx_idle_span(const fldi_psk_t *m);

/** Worst-case samples one tx_end call needs. */
int fldi_psk_tx_end_span(const fldi_psk_t *m);

#endif
