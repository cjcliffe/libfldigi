/* Copyright (c) 2004-2005 Pawel Jalocha, SP9VRC.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Private shared core for the Olivia and Contestia modems, ported
 * from FLDigi 4.1.23: src/include/jalocha/pj_mfsk.h and its
 * pj_struc/pj_fht/pj_cmpx/pj_fft/pj_gray/pj_lowpass3/pj_fifo
 * headers. Upstream shares this core between both modems; the port
 * does the same instead of duplicating it. Not installed; do not
 * include outside the Olivia and Contestia modules.
 */
#ifndef LIBFLDIGI_PJ_CORE_H
#define LIBFLDIGI_PJ_CORE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    double re;
    double im;
} pj_cmpx_t;

typedef struct {
    uint32_t s[31];
    int f;
    int r;
} pj_rand_t;

void pj_rand_init(pj_rand_t *r);
int pj_rand_next(pj_rand_t *r);

size_t pj_exp2(uint32_t x);
size_t pj_log2(uint32_t x);

uint8_t pj_gray8(uint8_t binary);
uint8_t pj_binary8(uint8_t gray);

void pj_fht_d(double *data, size_t len);
void pj_ifht_i8(int8_t *data, size_t len);

typedef struct {
    double o1;
    double o2;
    double out;
} pj_lp3_t;

void pj_lp3_process(pj_lp3_t *f, double inp, double weight);
void pj_lp3_set(pj_lp3_t *f, double level);

typedef struct {
    uint8_t *data;
    size_t len;
    size_t rptr;
    size_t wptr;
} pj_fifo8_t;

void pj_fifo8_init(pj_fifo8_t *f);
void pj_fifo8_free(pj_fifo8_t *f);
int pj_fifo8_preset(pj_fifo8_t *f);
void pj_fifo8_reset(pj_fifo8_t *f);
int pj_fifo8_write(pj_fifo8_t *f, uint8_t val);
int pj_fifo8_read(pj_fifo8_t *f, uint8_t *val);
int pj_fifo8_empty(pj_fifo8_t *f);
size_t pj_fifo8_ready(pj_fifo8_t *f);

typedef struct {
    pj_lp3_t *data;
    size_t width;
    size_t len;
    size_t ptr;
} pj_syncbuf_t;

void pj_syncbuf_init(pj_syncbuf_t *b);
void pj_syncbuf_free(pj_syncbuf_t *b);
int pj_syncbuf_preset(pj_syncbuf_t *b);
void pj_syncbuf_clear(pj_syncbuf_t *b);
pj_lp3_t *pj_syncbuf_abs(pj_syncbuf_t *b, size_t idx);
pj_lp3_t *pj_syncbuf_curr(pj_syncbuf_t *b);
void pj_syncbuf_inc(pj_syncbuf_t *b);

typedef struct {
    uint64_t *data;
    size_t width;
    size_t len;
    size_t ptr;
} pj_pipebuf_t;

void pj_pipebuf_init(pj_pipebuf_t *b);
void pj_pipebuf_free(pj_pipebuf_t *b);
int pj_pipebuf_preset(pj_pipebuf_t *b);
void pj_pipebuf_clear(pj_pipebuf_t *b);
uint64_t *pj_pipebuf_curr(pj_pipebuf_t *b);
void pj_pipebuf_inc(pj_pipebuf_t *b);

typedef struct {
    double *tap;
    double output;
    size_t len;
    size_t ptr;
} pj_box_t;

void pj_box_init(pj_box_t *f);
void pj_box_free(pj_box_t *f);
int pj_box_preset(pj_box_t *f);
void pj_box_process(pj_box_t *f, double inp);

typedef struct {
    double *elem;
    size_t len;
    size_t space;
} pj_seq_t;

void pj_seq_init(pj_seq_t *s);
void pj_seq_free(pj_seq_t *s);
int pj_seq_ensure(pj_seq_t *s, size_t req);
void pj_seq_delete(pj_seq_t *s, size_t idx, size_t len);
void pj_seq_clear(pj_seq_t *s);

typedef struct {
    pj_cmpx_t *twiddle;
    size_t *bitrev;
    size_t len;
} pj_fft_t;

void pj_fft_init(pj_fft_t *f);
void pj_fft_free(pj_fft_t *f);
int pj_fft_preset(pj_fft_t *f, size_t len);
void pj_fft_process(pj_fft_t *f, pj_cmpx_t *data);
void pj_fft_separ(pj_fft_t *f, const pj_cmpx_t *in, pj_cmpx_t *re,
    pj_cmpx_t *im);
void pj_fft_join(pj_fft_t *f, const pj_cmpx_t *re,
    const pj_cmpx_t *im, pj_cmpx_t *out);

typedef struct {
    size_t tap_len;
    size_t over_sampling;
    double upper_freq;
    double output_rate;
    size_t filter_len;
    double *filter_shape;
    double *input_tap;
    size_t input_ptr;
    size_t input_wrap;
    double output_time;
    double output_period;
    double output_before;
    double output_after;
    size_t output_ptr;
} pj_conv_t;

void pj_conv_init(pj_conv_t *c);
void pj_conv_free(pj_conv_t *c);
void pj_conv_default(pj_conv_t *c);
int pj_conv_preset(pj_conv_t *c);
void pj_conv_reset(pj_conv_t *c);
int pj_conv_process(pj_conv_t *c, const double *in, size_t n,
    double *out);
int pj_conv_process_seq(pj_conv_t *c, const double *in, size_t n,
    pj_seq_t *out);

typedef struct {
    size_t symbol_len;
    size_t first_carrier;
    size_t bits_per_symbol;
    int use_gray;
    size_t carriers;
    size_t symbol_separ;
    int symbol_phase;
    int reverse;
    double *cos_table;
    double *out_tap;
    size_t tap_ptr;
    size_t wrap_mask;
    pj_rand_t rand;
} pj_mod_t;

void pj_mod_init(pj_mod_t *m);
void pj_mod_free(pj_mod_t *m);
void pj_mod_default(pj_mod_t *m);
int pj_mod_preset(pj_mod_t *m);
void pj_mod_send(pj_mod_t *m, uint8_t symbol);
int pj_mod_output(pj_mod_t *m, double *out);

typedef struct {
    size_t symbol_len;
    size_t first_carrier;
    size_t bits_per_symbol;
    int use_gray;
    size_t decode_margin;
    int equalizer_depth;
    int reverse;
    size_t carriers;
    size_t symbol_separ;
    size_t decode_width;
    size_t symbol_separ2;
    size_t wrap_mask;
    double *inp_tap;
    size_t inp_ptr;
    double *symbol_shape;
    pj_fft_t fft;
    pj_cmpx_t *fft_buff;
    size_t spectra_len;
    pj_cmpx_t *spectra[2];
    double *energy[2];
} pj_demod_t;

void pj_demod_init(pj_demod_t *d);
void pj_demod_free(pj_demod_t *d);
void pj_demod_default(pj_demod_t *d);
int pj_demod_preset(pj_demod_t *d);
void pj_demod_process(pj_demod_t *d, const double *in);
void pj_demod_softdec(pj_demod_t *d, double *symbol, size_t slice,
    int freq_offset);

typedef struct {
    size_t bits_per_symbol;
    size_t bits_per_character;
    size_t symbols;
    size_t symbols_per_block;
    int contestia;
    uint64_t scrambling_code;
    int8_t *fht_buffer;
    uint8_t *output_block;
} pj_fecenc_t;

void pj_fecenc_init(pj_fecenc_t *e);
void pj_fecenc_free(pj_fecenc_t *e);
void pj_fecenc_default(pj_fecenc_t *e);
int pj_fecenc_preset(pj_fecenc_t *e);
void pj_fecenc_encode(pj_fecenc_t *e, const uint8_t *in);

typedef struct {
    size_t bits_per_symbol;
    size_t bits_per_character;
    size_t symbols;
    size_t symbols_per_block;
    float signal;
    float noise_energy;
    uint8_t *output_block;
    int contestia;
    uint64_t scrambling_code;
    size_t input_len;
    double *input_buffer;
    size_t input_ptr;
    double *fht_buffer;
} pj_softdec_t;

void pj_softdec_init(pj_softdec_t *d);
void pj_softdec_free(pj_softdec_t *d);
void pj_softdec_default(pj_softdec_t *d);
int pj_softdec_preset(pj_softdec_t *d);
int pj_softdec_preset_copy(pj_softdec_t *d, const pj_softdec_t *ref);
void pj_softdec_reset(pj_softdec_t *d);
void pj_softdec_input(pj_softdec_t *d, const double *symbol);
void pj_softdec_process(pj_softdec_t *d);
size_t pj_softdec_output(pj_softdec_t *d, uint64_t *packed);

typedef struct {
    int contestia;
    size_t tones;
    size_t bandwidth;
    double sample_rate;
    double output_sample_rate;
    float fcm;
    int reverse;
    size_t bits_per_symbol;
    size_t symbols_per_block;
    size_t max_output_len;
    int state;
    pj_fifo8_t input;
    uint8_t input_block[8];
    pj_fecenc_t encoder;
    size_t symbol_ptr;
    pj_mod_t modulator;
    double *modulator_output;
    pj_conv_t converter;
    double *converter_output;
} pj_tx_t;

void pj_tx_init(pj_tx_t *t);
void pj_tx_free(pj_tx_t *t);
int pj_tx_preset(pj_tx_t *t);
void pj_tx_start(pj_tx_t *t);
void pj_tx_stop(pj_tx_t *t);
int pj_tx_running(pj_tx_t *t);
int pj_tx_postamble(pj_tx_t *t);
void pj_tx_putchar(pj_tx_t *t, uint8_t c);
size_t pj_tx_ready(pj_tx_t *t);
int pj_tx_output(pj_tx_t *t, double *out);

typedef struct {
    size_t window_len;
    size_t wrap_mask;
    double *inp_tap;
    size_t inp_ptr;
    double *out_tap;
    size_t out_ptr;
    double *window_shape;
    size_t slice_separ;
    pj_fft_t fft;
    pj_cmpx_t *fft_buff;
    size_t spectra_len;
    pj_cmpx_t *spectra[2];
    double *output;
    double *energy;
    pj_box_t filter;
} pj_inproc_t;

void pj_inproc_init(pj_inproc_t *p);
void pj_inproc_free(pj_inproc_t *p);
void pj_inproc_default(pj_inproc_t *p);
int pj_inproc_preset(pj_inproc_t *p);
void pj_inproc_reset(pj_inproc_t *p);
int pj_inproc_process(pj_inproc_t *p, const double *in);

typedef struct {
    int contestia;
    size_t tones;
    size_t bandwidth;
    size_t sync_margin;
    size_t sync_integ_len;
    double sync_threshold;
    double sample_rate;
    double input_sample_rate;
    float fcm;
    int reverse;
    size_t bits_per_symbol;
    size_t symbols_per_block;
    pj_conv_t converter;
    pj_seq_t input_buffer;
    pj_inproc_t input_processor;
    pj_demod_t demodulator;
    size_t freq_offsets;
    size_t block_phases;
    pj_softdec_t ref_decoder;
    pj_softdec_t *decoder;
    size_t block_phase;
    pj_syncbuf_t sync_noise;
    pj_syncbuf_t sync_signal;
    double sync_weight;
    double sync_best_signal;
    size_t sync_best_phase;
    size_t sync_best_offset;
    double sync_snr;
    pj_pipebuf_t *decode_pipe;
    pj_fifo8_t output;
} pj_rx_t;

void pj_rx_init(pj_rx_t *r);
void pj_rx_free(pj_rx_t *r);
int pj_rx_preset(pj_rx_t *r);
void pj_rx_reset(pj_rx_t *r);
int pj_rx_process(pj_rx_t *r, const double *in, size_t n);
void pj_rx_flush(pj_rx_t *r);
int pj_rx_getchar(pj_rx_t *r, uint8_t *c);

#endif
