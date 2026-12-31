/* Copyright (c) 2014 Dave Freese, W1HKJ, Remi Chateauneu, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * NAVTEX modem ported from FLDigi 4.1.23: src/navtex/navtex.cxx
 * with the rtty response from src/filters/fftfilt.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <limits.h>

#include <fldigi/navtex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define NAVTEX_TWOPI (2.0 * M_PI)
#define NAVTEX_RATE 11025
#define NAVTEX_BAUD 100
#define NAVTEX_DEVIATION 85
#define NAVTEX_FFTLEN 512
#define NAVTEX_BLK 256
#define NAVTEX_BITLEN ((int)(1.0 / NAVTEX_BAUD * NAVTEX_RATE))

typedef struct {
    double re, im;
} navtex_cmplx;

/* Double-precision overlap-add filter matching upstream fftfilt
 * with the rtty response. NAVTEX bit timing walks on envelope
 * noise, so the float shared core cannot hold it; the radix-2
 * FFT below differs from Green FFT only in summation order. */
typedef struct {
    navtex_cmplx timedata[NAVTEX_FFTLEN];
    navtex_cmplx freqdata[NAVTEX_FFTLEN];
    navtex_cmplx ovlbuf[NAVTEX_BLK];
    navtex_cmplx output[NAVTEX_BLK];
    int inptr;
    int pass;
} navtex_filt;

#define NAVTEX_NTWID 511

static void navtex_fft(navtex_cmplx *a,
    const navtex_cmplx *twiddle, int inverse)
{
    int i, j, s, k, m, base;

    j = 0;
    for (i = 1; i < NAVTEX_FFTLEN; i++) {
        int bit = NAVTEX_FFTLEN >> 1;

        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            navtex_cmplx t = a[i];

            a[i] = a[j];
            a[j] = t;
        }
    }
    base = 0;
    for (s = 1; s <= 9; s++) {
        m = 1 << s;
        for (k = 0; k < NAVTEX_FFTLEN; k += m) {
            for (j = 0; j < m / 2; j++) {
                navtex_cmplx w = twiddle[base + j];
                navtex_cmplx u = a[k + j];
                navtex_cmplx v = a[k + j + m / 2];
                double vr, vi;

                if (inverse)
                    w.im = -w.im;
                vr = v.re * w.re - v.im * w.im;
                vi = v.re * w.im + v.im * w.re;
                a[k + j].re = u.re + vr;
                a[k + j].im = u.im + vi;
                a[k + j + m / 2].re = u.re - vr;
                a[k + j + m / 2].im = u.im - vi;
            }
        }
        base += m / 2;
    }
    if (inverse) {
        for (i = 0; i < NAVTEX_FFTLEN; i++) {
            a[i].re /= NAVTEX_FFTLEN;
            a[i].im /= NAVTEX_FFTLEN;
        }
    }
}

static double navtex_sinc(double x)
{
    return (fabs(x) < 1e-10) ? 1.0 :
        (sin(M_PI * x) / (M_PI * x));
}

static void navtex_design(navtex_cmplx *h, double f)
{
    int i;

    f *= 1.4;
    for (i = 0; i < NAVTEX_BLK; i++) {
        double x = (double)i / (double)NAVTEX_BLK;
        double dht = x <= 0 ? 1.0 :
            x > 2.0 * f ? 0.0 :
            cos((M_PI * x) / (f * 4.0));

        dht *= dht;
        dht /= navtex_sinc(2.0 * i * f);
        h[i].re = dht * cos((double)i * (-0.5 * M_PI));
        h[i].im = dht * sin((double)i * (-0.5 * M_PI));
        h[(NAVTEX_FFTLEN - i) % NAVTEX_FFTLEN].re =
            dht * cos((double)i * (0.5 * M_PI));
        h[(NAVTEX_FFTLEN - i) % NAVTEX_FFTLEN].im =
            dht * sin((double)i * (0.5 * M_PI));
    }
}

static int navtex_filt_run(const navtex_cmplx *resp,
    const navtex_cmplx *twiddle, navtex_filt *f,
    navtex_cmplx in, const navtex_cmplx **out)
{
    int i;

    f->timedata[f->inptr++] = in;
    if (f->inptr < NAVTEX_BLK)
        return 0;
    if (f->pass)
        f->pass--;
    for (i = 0; i < NAVTEX_FFTLEN; i++)
        f->freqdata[i] = f->timedata[i];
    navtex_fft(f->freqdata, twiddle, 0);
    for (i = 0; i < NAVTEX_FFTLEN; i++) {
        double re = f->freqdata[i].re * resp[i].re -
            f->freqdata[i].im * resp[i].im;
        double im = f->freqdata[i].re * resp[i].im +
            f->freqdata[i].im * resp[i].re;

        f->freqdata[i].re = re;
        f->freqdata[i].im = im;
    }
    navtex_fft(f->freqdata, twiddle, 1);
    for (i = 0; i < NAVTEX_BLK; i++) {
        f->output[i].re =
            f->ovlbuf[i].re + f->freqdata[i].re;
        f->output[i].im =
            f->ovlbuf[i].im + f->freqdata[i].im;
        f->ovlbuf[i] = f->freqdata[i + NAVTEX_BLK];
    }
    f->inptr = 0;
    if (f->pass)
        return 0;
    *out = f->output;
    return NAVTEX_BLK;
}

static const unsigned char navtex_ltrs[128] = {
    '_', '_', '_', '_', '_', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', 'J',
    '_', '_', '_', 'F', '_', 'C', 'K', '_',
    '_', '_', '_', '_', '_', '_', '_', 'W',
    '_', '_', '_', 'Y', '_', 'P', 'Q', '_',
    '_', '_', '_', '_', '_', 'G', '_', '_',
    '_', 'M', 'X', '_', 'V', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', 'A',
    '_', '_', '_', 'S', '_', 'I', 'U', '_',
    '_', '_', '_', 'D', '_', 'R', 'E', '_',
    '_', 'N', '_', '_', ' ', '_', '_', '_',
    '_', '_', '_', 'Z', '_', 'L', '_', '_',
    '_', 'H', '_', '_', '\n', '_', '_', '_',
    '_', 'O', 'B', '_', 'T', '_', '_', '_',
    '\r', '_', '_', '_', '_', '_', '_', '_'
};

static const unsigned char navtex_figs[128] = {
    '_', '_', '_', '_', '_', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', '\'',
    '_', '_', '_', '!', '_', ':', '(', '_',
    '_', '_', '_', '_', '_', '_', '_', '2',
    '_', '_', '_', '6', '_', '0', '1', '_',
    '_', '_', '_', '_', '_', '&', '_', '_',
    '_', '.', '/', '_', ';', '_', '_', '_',
    '_', '_', '_', '_', '_', '_', '_', '-',
    '_', '_', '_', '\x07', '_', '8', '7', '_',
    '_', '_', '_', '$', '_', '4', '3', '_',
    '_', ',', '_', '_', ' ', '_', '_', '_',
    '_', '_', '_', '"', '_', ')', '_', '_',
    '_', '#', '_', '_', '\n', '_', '_', '_',
    '_', '9', '?', '_', '5', '_', '_', '_',
    '\r', '_', '_', '_', '_', '_', '_', '_'
};

#define NAVTEX_LTRS 0x5a
#define NAVTEX_FIGS 0x36
#define NAVTEX_ALPHA 0x0f
#define NAVTEX_BETA 0x33
#define NAVTEX_CHAR32 0x6a
#define NAVTEX_REP 0x66
#define NAVTEX_BELL 0x07

static int navtex_check_bits(int v)
{
    int bc = 0;

    while (v != 0) {
        bc++;
        v &= v - 1;
    }
    return bc == 4;
}

typedef struct {
    unsigned char ltrs_to_code[128];
    unsigned char figs_to_code[128];
} navtex_ccir;

static void navtex_ccir_init(navtex_ccir *c)
{
    int code;

    memset(c->ltrs_to_code, 0, 128);
    memset(c->figs_to_code, 0, 128);
    for (code = 0; code < 128; code++) {
        if (navtex_check_bits(code)) {
            unsigned char figv = navtex_figs[code];
            unsigned char ltrv = navtex_ltrs[code];

            if (figv != '_')
                c->figs_to_code[figv] = (unsigned char)code;
            if (ltrv != '_')
                c->ltrs_to_code[ltrv] = (unsigned char)code;
        }
    }
}

static int navtex_bytes_to_code(const int *pos)
{
    int code = 0;
    int i;

    for (i = 0; i < 7; i++)
        code |= ((pos[i] > 0) << i);
    return code;
}

static int navtex_code_to_char(int code, int shift)
{
    const unsigned char *target =
        shift ? navtex_figs : navtex_ltrs;

    if (target[code] != '_')
        return target[code];
    return -code;
}

struct fldi_navtex {
    fldi_navtex_config_t cfg;
    double frequency;
    double txlevel;
    double mark_f;
    double space_f;
    navtex_ccir ccir;
    navtex_cmplx resp[NAVTEX_FFTLEN];
    navtex_cmplx twiddle[NAVTEX_NTWID];
    navtex_filt mark_filt;
    navtex_filt space_filt;
    double mark_phase;
    double space_phase;
    double early_acc;
    double prompt_acc;
    double late_acc;
    int sample_count;
    double bit_sample_count;
    double next_early;
    double next_prompt;
    double next_late;
    double avg_early;
    double avg_prompt;
    double avg_late;
    int bit_values[100];
    int bit_cursor;
    int shift;
    int pulse_edge;
    int error_count;
    int alpha_phase;
    int state;
    double mark_env;
    double space_env;
    double mark_noise;
    double space_noise;
    int last_char;
    double tx_phase;
    int tx_shift;
    int tx_hist[2];
    int tx_nhist;
    int msg_counter;
};

void fldi_navtex_default_config(fldi_navtex_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->variant = FLDI_NAVTEX_NAVTEX;
    cfg->center_hz = 1000.0f;
    cfg->txlevel_db = -3.0f;
    cfg->reverse = 0;
}

int fldi_navtex_native_rate(fldi_navtex_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_NAVTEX_VARIANT_COUNT)
        return -1;
    return NAVTEX_RATE;
}

static int navtex_valid(const fldi_navtex_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->variant < 0 ||
        cfg->variant >= FLDI_NAVTEX_VARIANT_COUNT)
        return 0;
    if (!(cfg->center_hz >= 0.0f && cfg->center_hz <= 4000.0f))
        return 0;
    if (!isfinite(cfg->txlevel_db))
        return 0;
    return 1;
}

static void navtex_filt_reset(navtex_filt *f)
{
    memset(f->timedata, 0, sizeof(f->timedata));
    memset(f->freqdata, 0, sizeof(f->freqdata));
    memset(f->ovlbuf, 0, sizeof(f->ovlbuf));
    memset(f->output, 0, sizeof(f->output));
    f->inptr = 0;
    f->pass = 1;
}

static void navtex_build(fldi_navtex_t *m)
{
    double f = (double)NAVTEX_BAUD / (double)NAVTEX_RATE;
    int s, j, base = 0;

    m->mark_f = m->cfg.center_hz + NAVTEX_DEVIATION;
    m->space_f = m->cfg.center_hz - NAVTEX_DEVIATION;
    m->mark_phase = 0;
    m->space_phase = 0;
    navtex_design(m->resp, f);
    for (s = 1; s <= 9; s++) {
        int mlen = 1 << s;

        for (j = 0; j < mlen / 2; j++) {
            double ang = NAVTEX_TWOPI * j / mlen;

            m->twiddle[base + j].re = cos(ang);
            m->twiddle[base + j].im = -sin(ang);
        }
        base += mlen / 2;
    }
    navtex_filt_reset(&m->mark_filt);
    navtex_filt_reset(&m->space_filt);
    m->bit_sample_count =
        NAVTEX_RATE * (1.0 / NAVTEX_BAUD);
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    if (m->txlevel > 0.95)
        m->txlevel = 0.95;
    m->frequency = m->cfg.center_hz;
}

static void navtex_rx_reset(fldi_navtex_t *m)
{
    int i;

    m->state = 0;
    m->early_acc = 0;
    m->prompt_acc = 0;
    m->late_acc = 0;
    m->sample_count = 0;
    m->next_early = 0;
    m->next_prompt = m->bit_sample_count / 5;
    m->next_late = m->bit_sample_count * 2 / 5;
    m->avg_early = 0;
    m->avg_prompt = 0;
    m->avg_late = 0;
    m->error_count = 0;
    for (i = 0; i < 100; i++)
        m->bit_values[i] = 0;
    m->bit_cursor = 0;
    m->shift = 0;
    m->pulse_edge = 0;
    m->alpha_phase = 0;
    m->mark_env = 0;
    m->space_env = 0;
    m->mark_noise = 0;
    m->space_noise = 0;
    m->last_char = 0;
    navtex_filt_reset(&m->mark_filt);
    navtex_filt_reset(&m->space_filt);
}

fldi_navtex_t *fldi_navtex_alloc(const fldi_navtex_config_t *cfg)
{
    fldi_navtex_config_t use;
    fldi_navtex_t *m;

    if (cfg == NULL) {
        fldi_navtex_default_config(&use);
        cfg = &use;
    }
    if (!navtex_valid(cfg))
        return NULL;
    m = (fldi_navtex_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    navtex_ccir_init(&m->ccir);
    navtex_build(m);
    navtex_rx_reset(m);
    m->tx_phase = 0;
    m->tx_shift = 0;
    m->tx_nhist = 0;
    m->msg_counter = 1;
    return m;
}

void fldi_navtex_free(fldi_navtex_t *m)
{
    if (m == NULL)
        return;
    free(m);
}

int fldi_navtex_apply_config(fldi_navtex_t *m,
    const fldi_navtex_config_t *cfg)
{
    if (m == NULL || !navtex_valid(cfg))
        return -1;
    m->cfg = *cfg;
    navtex_build(m);
    navtex_rx_reset(m);
    m->tx_phase = 0;
    m->tx_shift = 0;
    m->tx_nhist = 0;
    m->msg_counter = 1;
    return 0;
}

void fldi_navtex_reset_rx(fldi_navtex_t *m)
{
    if (m == NULL)
        return;
    navtex_rx_reset(m);
}

static void navtex_send_tone(fldi_navtex_t *m, double freq,
    int nsamples, float *out, int cap, int *produced)
{
    double ratio = NAVTEX_TWOPI * freq / NAVTEX_RATE;
    int i;

    for (i = 0; i < nsamples; i++) {
        double v;

        m->tx_phase += ratio;
        v = 0.9 * sin(m->tx_phase) * m->txlevel;
        if (m->tx_phase > NAVTEX_TWOPI)
            m->tx_phase -= NAVTEX_TWOPI;
        if (v > 0.95)
            v = 0.95;
        else if (v < -0.95)
            v = -0.95;
        if (*produced < cap)
            out[*produced] = (float)v;
        (*produced)++;
    }
}

static void navtex_send_code(fldi_navtex_t *m, int code,
    float *out, int cap, int *produced)
{
    int bit;

    for (bit = 0; bit < 7; bit++)
        navtex_send_tone(m,
            (code & (1 << bit)) ? m->mark_f : m->space_f,
            NAVTEX_BITLEN, out, cap, produced);
}

static void navtex_send_pair(fldi_navtex_t *m, int first,
    int second, float *out, int cap, int *produced)
{
    navtex_send_code(m, first, out, cap, produced);
    navtex_send_code(m, second, out, cap, produced);
}

static int navtex_tx_encode_char(fldi_navtex_t *m, int c,
    int *codes)
{
    int ch = toupper(c);
    int n = 0;

    if (ch < 0 || ch >= 128)
        return 0;
    if (m->tx_shift && m->ccir.figs_to_code[ch] != 0)
        codes[n++] = m->ccir.figs_to_code[ch];
    else if (!m->tx_shift && m->ccir.ltrs_to_code[ch] != 0)
        codes[n++] = m->ccir.ltrs_to_code[ch];
    else if (m->ccir.figs_to_code[ch] != 0) {
        m->tx_shift = 1;
        codes[n++] = NAVTEX_FIGS;
        codes[n++] = m->ccir.figs_to_code[ch];
    } else if (m->ccir.ltrs_to_code[ch] != 0) {
        m->tx_shift = 0;
        codes[n++] = NAVTEX_LTRS;
        codes[n++] = m->ccir.ltrs_to_code[ch];
    }
    return n;
}

static void navtex_tx_feed_code(fldi_navtex_t *m, int code,
    float *out, int cap, int *produced)
{
    int pair = NAVTEX_ALPHA;

    if (m->tx_nhist >= 2)
        pair = m->tx_hist[0];
    navtex_send_pair(m, code, pair, out, cap, produced);
    m->tx_hist[0] = m->tx_hist[1];
    m->tx_hist[1] = code;
    if (m->tx_nhist < 2)
        m->tx_nhist++;
}

static void navtex_tx_feed_text(fldi_navtex_t *m, const char *s,
    float *out, int cap, int *produced)
{
    while (*s) {
        int codes[2];
        int i, k = navtex_tx_encode_char(m,
            *(const unsigned char *)s, codes);

        for (i = 0; i < k; i++)
            navtex_tx_feed_code(m, codes[i], out, cap,
                produced);
        s++;
    }
}

int fldi_navtex_tx_begin(fldi_navtex_t *m, float *out, int cap)
{
    char preamble[16];
    int produced = 0;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    m->tx_shift = 0;
    m->tx_nhist = 0;
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX)
        navtex_send_tone(m, m->frequency,
            (int)(10.0 * NAVTEX_RATE), out, cap, &produced);
    navtex_send_pair(m, NAVTEX_REP, NAVTEX_ALPHA, out, cap,
        &produced);
    navtex_send_pair(m, NAVTEX_REP, NAVTEX_ALPHA, out, cap,
        &produced);
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX) {
        snprintf(preamble, sizeof(preamble), "ZCZC ZI%02d\r\n",
            m->msg_counter);
        m->msg_counter = (m->msg_counter + 1) % 100;
        navtex_tx_feed_text(m, preamble, out, cap, &produced);
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_navtex_tx_putc(fldi_navtex_t *m, int c, float *out,
    int cap)
{
    char s[2];
    int produced = 0;

    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    s[0] = (char)c;
    s[1] = '\0';
    navtex_tx_feed_text(m, s, out, cap, &produced);
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_navtex_tx_end(fldi_navtex_t *m, float *out, int cap)
{
    int produced = 0;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX)
        navtex_tx_feed_text(m, "\r\nNNNN\r\n\n", out, cap,
            &produced);
    navtex_send_pair(m, NAVTEX_CHAR32, m->tx_hist[0], out,
        cap, &produced);
    navtex_send_pair(m, NAVTEX_CHAR32, m->tx_hist[1], out,
        cap, &produced);
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX)
        navtex_send_tone(m, m->frequency,
            (int)(2.0 * NAVTEX_RATE), out, cap, &produced);
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_navtex_tx_begin_span(const fldi_navtex_t *m)
{
    if (m == NULL)
        return -1;
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX)
        return (int)(10.0 * NAVTEX_RATE) +
            28 * 7 * NAVTEX_BITLEN;
    return 4 * 7 * NAVTEX_BITLEN;
}

int fldi_navtex_tx_char_span(const fldi_navtex_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * 2 * 7 * NAVTEX_BITLEN;
}

int fldi_navtex_tx_end_span(const fldi_navtex_t *m)
{
    if (m == NULL)
        return -1;
    if (m->cfg.variant == FLDI_NAVTEX_NAVTEX)
        return 36 * 7 * NAVTEX_BITLEN +
            (int)(2.0 * NAVTEX_RATE);
    return 4 * 7 * NAVTEX_BITLEN;
}

static double navtex_decayavg(double avg, double in, int w)
{
    if (w <= 1)
        return in;
    return (in - avg) / (double)w + avg;
}

static void navtex_emit(fldi_navtex_t *m, char *out, int cap,
    int *produced, char c)
{
    (void)m;
    if (*produced < cap)
        out[*produced] = c;
    (*produced)++;
}

static void navtex_filter_print(fldi_navtex_t *m, int c,
    char *out, int cap, int *produced)
{
    if (c == NAVTEX_BELL)
        navtex_emit(m, out, cap, produced, '\'');
    else if (c != -1 && c != '\r' && c != NAVTEX_ALPHA &&
        c != NAVTEX_REP)
        navtex_emit(m, out, cap, produced, (char)c);
}

static int navtex_valid_at(const int *pos)
{
    int count = 0, i;

    for (i = 0; i < 7; i++) {
        if (pos[i] > 0)
            count++;
    }
    return count == 4;
}

static void navtex_flip_smallest(int *pos)
{
    int min_zero = INT_MIN, min_one = INT_MAX;
    int min_zero_pos = -1, min_one_pos = -1;
    int count_zero = 0, count_one = 1;
    int val, i;

    for (i = 0; i < 7; i++) {
        val = pos[i];
        if (val < 0) {
            count_zero++;
            if (val > min_zero) {
                min_zero = val;
                min_zero_pos = i;
            }
        } else {
            count_one++;
            if (val < min_one) {
                min_one = val;
                min_one_pos = i;
            }
        }
    }
    if (count_zero == 4)
        pos[min_zero_pos] = -pos[min_zero_pos];
    else if (count_one == 5)
        pos[min_one_pos] = -pos[min_one_pos];
}

static int navtex_find_alpha(fldi_navtex_t *m)
{
    int best_offset = 0;
    int best_score = 0;
    int offset, i;

    for (offset = 35; offset < 35 + 14; offset++) {
        int score = 0;
        int reps = 0;
        int limit = 100 - 7;

        for (i = offset; i < limit; i += 7) {
            if (navtex_valid_at(&m->bit_values[i])) {
                int ri = i - 35;
                int code = navtex_bytes_to_code(
                    &m->bit_values[i]);
                int rep = navtex_bytes_to_code(
                    &m->bit_values[ri]);

                score++;
                if (code == rep) {
                    if (code == NAVTEX_ALPHA ||
                        code == NAVTEX_REP) {
                        score = 0;
                        continue;
                    }
                    reps++;
                } else if (code == NAVTEX_ALPHA) {
                    int rj = i - 7;
                    int r2 = navtex_bytes_to_code(
                        &m->bit_values[rj]);

                    if (r2 == NAVTEX_REP)
                        reps++;
                }
            }
        }
        if (reps >= 3 && score + reps > best_score) {
            best_score = score + reps;
            best_offset = offset;
        }
    }
    if (best_score > 8)
        return best_offset;
    return -1;
}

static void navtex_process_char(fldi_navtex_t *m, int chr,
    char *out, int cap, int *produced)
{
    switch (chr) {
    case NAVTEX_REP:
        if (m->last_char == NAVTEX_REP)
            m->alpha_phase = 0;
        break;
    case NAVTEX_ALPHA:
        break;
    case NAVTEX_BETA:
        break;
    case NAVTEX_CHAR32:
        break;
    case NAVTEX_LTRS:
        m->shift = 0;
        break;
    case NAVTEX_FIGS:
        m->shift = 1;
        break;
    default:
        chr = navtex_code_to_char(chr, m->shift);
        if (chr >= 0)
            navtex_filter_print(m, chr, out, cap, produced);
        break;
    }
    m->last_char = chr;
}

static int navtex_process_bytes(fldi_navtex_t *m, int cursor,
    char *out, int cap, int *produced)
{
    int code = navtex_bytes_to_code(&m->bit_values[cursor]);
    int success = 0;

    if (navtex_check_bits(code)) {
        success = 1;
        goto decode;
    }
    if (cursor - 35 < 0)
        return -1;
    {
        int i, calc, avg[7];
        int reppos = cursor - 35;
        int rep = navtex_bytes_to_code(&m->bit_values[reppos]);

        if (navtex_check_bits(rep)) {
            if (rep == NAVTEX_REP)
                return 0;
            code = rep;
            goto decode;
        }
        for (i = 0; i < 7; i++) {
            int a = m->bit_values[cursor + i];
            int r = m->bit_values[reppos + i];

            avg[i] = a + r;
        }
        calc = navtex_bytes_to_code(avg);
        if (navtex_check_bits(calc)) {
            code = calc;
            success = -1;
            goto decode;
        }
        navtex_flip_smallest(&m->bit_values[cursor]);
        calc = navtex_bytes_to_code(&m->bit_values[cursor]);
        if (navtex_check_bits(calc)) {
            code = calc;
            success = -1;
            goto decode;
        }
        navtex_flip_smallest(&m->bit_values[reppos]);
        calc = navtex_bytes_to_code(&m->bit_values[reppos]);
        if (navtex_check_bits(calc)) {
            code = calc;
            success = -1;
            goto decode;
        }
        navtex_flip_smallest(avg);
        calc = navtex_bytes_to_code(avg);
        if (navtex_check_bits(calc)) {
            code = calc;
            success = -1;
            goto decode;
        }
        return -2;
    }
decode:
    navtex_process_char(m, code, out, cap, produced);
    return success;
}

static void navtex_handle_bit(fldi_navtex_t *m, int acc,
    char *out, int cap, int *produced)
{
    int i, offset = 0;

    for (i = 0; i < 99; i++)
        m->bit_values[i] = m->bit_values[i + 1];
    m->bit_values[99] = acc;
    if (m->bit_cursor > 0)
        m->bit_cursor--;
    if (m->state == 1) {
        offset = navtex_find_alpha(m);
        if (offset >= 0) {
            m->state = 2;
            m->bit_cursor = offset;
            m->alpha_phase = 1;
        } else
            m->state = 0;
    }
    if (m->state == 2) {
        if (m->bit_cursor < 100 - 7) {
            if (m->alpha_phase) {
                int ret = navtex_process_bytes(m,
                    m->bit_cursor, out, cap, produced);

                m->error_count -= ret;
                if (m->error_count > 5)
                    m->state = 0;
                if (m->error_count < 0)
                    m->error_count = 0;
            }
            m->alpha_phase = !m->alpha_phase;
            m->bit_cursor += 7;
        }
    }
}

static navtex_cmplx navtex_mixer(double *phase, double freq,
    double dv)
{
    double c = cos(*phase);
    double s = sin(*phase);
    navtex_cmplx z;

    z.re = c * dv - s * dv;
    z.im = c * dv + s * dv;
    *phase -= NAVTEX_TWOPI * freq / NAVTEX_RATE;
    if (*phase < -NAVTEX_TWOPI)
        *phase += NAVTEX_TWOPI;
    return z;
}

static double navtex_noise_decay(fldi_navtex_t *m, double avg,
    double value)
{
    int divisor;

    if (value < avg)
        divisor = (int)(m->bit_sample_count / 4);
    else
        divisor = (int)(m->bit_sample_count * 48);
    return navtex_decayavg(avg, value, divisor);
}

static double navtex_envelope_decay(fldi_navtex_t *m, double avg,
    double value)
{
    int divisor;

    if (value > avg)
        divisor = (int)(m->bit_sample_count / 4);
    else
        divisor = (int)(m->bit_sample_count * 16);
    return navtex_decayavg(avg, value, divisor);
}

static void navtex_multicorrelator(fldi_navtex_t *m)
{
    double slope;

    if (m->sample_count % (int)(m->bit_sample_count * 8))
        return;
    slope = m->avg_late - m->avg_early;
    if (m->avg_prompt * 1.05 < m->avg_early &&
        m->avg_prompt * 1.05 < m->avg_late) {
        if (m->avg_early > m->avg_late) {
            slope = m->next_early - m->next_prompt;
            slope = fmod(slope - m->bit_sample_count,
                m->bit_sample_count);
            m->avg_late = m->avg_prompt;
            m->avg_prompt = m->avg_early;
        } else {
            slope = m->next_late - m->next_prompt;
            slope = fmod(slope + m->bit_sample_count,
                m->bit_sample_count);
            m->avg_early = m->avg_prompt;
            m->avg_prompt = m->avg_late;
        }
    } else
        slope /= 1024;
    if (slope) {
        m->next_early += slope;
        m->next_prompt += slope;
        m->next_late += slope;
    }
}

int fldi_navtex_rx_feed(fldi_navtex_t *m, const float *samples,
    int n, char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        double dv = 32767.0 * (double)samples[i];
        navtex_cmplx zmark =
            navtex_mixer(&m->mark_phase, m->mark_f, dv);
        const navtex_cmplx *zp_mark, *zp_space;
        navtex_cmplx zspace;
        int n_out, k;

        navtex_filt_run(m->resp, m->twiddle, &m->mark_filt,
            zmark, &zp_mark);
        zspace = navtex_mixer(&m->space_phase, m->space_f,
            dv);
        n_out = navtex_filt_run(m->resp, m->twiddle,
            &m->space_filt, zspace, &zp_space);
        for (k = 0; k < n_out; k++) {
            double mark_abs = hypot((double)zp_mark[k].re,
                (double)zp_mark[k].im);
            double space_abs = hypot((double)zp_space[k].re,
                (double)zp_space[k].im);
            double noise_floor, logic_level;
            int mark_state, averaged = 0;

            navtex_multicorrelator(m);
            m->mark_env = navtex_envelope_decay(m,
                m->mark_env, mark_abs);
            m->mark_noise = navtex_noise_decay(m,
                m->mark_noise, mark_abs);
            m->space_env = navtex_envelope_decay(m,
                m->space_env, space_abs);
            m->space_noise = navtex_noise_decay(m,
                m->space_noise, space_abs);
            noise_floor =
                (m->space_noise + m->mark_noise) / 2.0;
            if (mark_abs > m->mark_env)
                mark_abs = m->mark_env;
            if (mark_abs < noise_floor)
                mark_abs = noise_floor;
            if (space_abs > m->space_env)
                space_abs = m->space_env;
            if (space_abs < noise_floor)
                space_abs = noise_floor;
            logic_level =
                (mark_abs - noise_floor) *
                (m->mark_env - noise_floor) -
                (space_abs - noise_floor) *
                (m->space_env - noise_floor) -
                0.5 * ((m->mark_env - noise_floor) *
                    (m->mark_env - noise_floor) -
                    (m->space_env - noise_floor) *
                    (m->space_env - noise_floor));
            mark_state = (int)log(1.0 + fabs(logic_level));
            if (logic_level < 0.0)
                mark_state = -mark_state;
            m->early_acc += mark_state;
            m->prompt_acc += mark_state;
            m->late_acc += mark_state;
            if (m->sample_count >= m->next_early) {
                m->avg_early = navtex_decayavg(m->avg_early,
                    fabs(m->early_acc), 64);
                m->next_early += m->bit_sample_count;
                m->early_acc = 0;
            }
            if (m->sample_count >= m->next_late) {
                m->avg_late = navtex_decayavg(m->avg_late,
                    fabs(m->late_acc), 64);
                m->next_late += m->bit_sample_count;
                m->late_acc = 0;
            }
            m->pulse_edge =
                m->sample_count >= m->next_prompt;
            if (m->pulse_edge) {
                m->avg_prompt = navtex_decayavg(
                    m->avg_prompt, fabs(m->prompt_acc),
                    64);
                m->next_prompt += m->bit_sample_count;
                averaged = (int)m->prompt_acc;
                if (m->cfg.reverse)
                    averaged = -averaged;
                m->prompt_acc = 0;
            }
            if (m->state == 0) {
                m->error_count = 0;
                m->shift = 0;
                m->state = 1;
            } else if (m->pulse_edge)
                navtex_handle_bit(m, averaged, out, cap,
                    &produced);
            m->sample_count++;
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_navtex_rx_max_chars(const fldi_navtex_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / 128 + 4;
}
