/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, with contributors.
 * Upstream: src/dtmf/dtmf.cxx and src/filters/filters.cxx,
 * FLDigi 4.1.23. */
#ifndef FLDIGI_DTMF_H
#define FLDIGI_DTMF_H

/** DTMF modem configuration. Use
 *  fldi_dtmf_default_config for
 *  upstream-equivalent defaults. */
typedef struct {
    int sample_rate; /* Sample rate in Hz. Default 8000. */
    int duration_ms; /* Tone and gap length in
                      * milliseconds. Default 50. */
    float txlevel_db; /* Transmit level in dB. Default -3. */
    double squelch_level; /* Detection floor; frames
                      * below ten times this read as
                      * silence. Default 5. */
} fldi_dtmf_config_t;

/** Opaque DTMF modem context. */
typedef struct fldi_dtmf fldi_dtmf_t;

/** Fill cfg with upstream-equivalent defaults. */
void fldi_dtmf_default_config(fldi_dtmf_config_t *cfg);

/** Allocate a modem. NULL cfg selects defaults. Returns NULL on
 *  invalid configuration or allocation failure. */
fldi_dtmf_t *fldi_dtmf_alloc(const fldi_dtmf_config_t *cfg);

/** Release a modem. NULL-safe. */
void fldi_dtmf_free(fldi_dtmf_t *m);

/** Apply a new configuration, resetting filters and decoder
 *  state. Returns 0, or -1 on invalid configuration
 *  (state unchanged). */
int fldi_dtmf_apply_config(fldi_dtmf_t *m,
    const fldi_dtmf_config_t *cfg);

/** Reset receive state. */
void fldi_dtmf_reset_rx(fldi_dtmf_t *m);

/** Feed n real samples at the configured rate; decoded bytes go
 *  to out. Returns bytes written, -1 on invalid arguments,
 *  or -2 when cap truncated the output. Performs no
 *  allocation. */
int fldi_dtmf_rx_feed(fldi_dtmf_t *m, const float *samples,
    int n, char *out, int cap);

/** Worst-case bytes one rx_feed call of n samples can emit. */
int fldi_dtmf_rx_max_chars(const fldi_dtmf_t *m, int n);

/** Start a transmission. Emits no audio; returns 0, or -1 on
 *  invalid arguments. */
int fldi_dtmf_tx_begin(fldi_dtmf_t *m, float *out, int cap);

/** Emit one text byte c. Valid DTMF characters send tones plus
 *  a gap; spaces, commas, and dashes send a double gap;
 *  anything else sends a single gap. Returns samples
 *  written, -1 on invalid arguments, or -2 when cap
 *  truncated the output (state still advanced). Performs no
 *  allocation. */
int fldi_dtmf_tx_putc(fldi_dtmf_t *m, int c, float *out,
    int cap);

/** End a transmission. Emits no audio; returns 0, or -1 on
 *  invalid arguments. */
int fldi_dtmf_tx_end(fldi_dtmf_t *m, float *out, int cap);

/** Worst-case samples one tx_putc call needs. */
int fldi_dtmf_tx_char_span(const fldi_dtmf_t *m);

#endif
