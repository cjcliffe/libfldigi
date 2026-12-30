/* Copyright (c) 2006-2014 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * IFKP modem ported from FLDigi 4.1.23: src/ifkp/ifkp.cxx,
 * src/ifkp/ifkp_varicode.cxx, src/filters/filters.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <fldigi/ifkp.h>
#include <fldigi/fft.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define IFKP_TWOPI (2.0 * M_PI)
#define IFKP_RATE 16000
#define IFKP_FFTSIZE 4096
#define IFKP_SYMLEN 4096
#define IFKP_SHIFT 256
#define IFKP_SPACING 3
#define IFKP_OFFSET 1
#define IFKP_NUMBINS 151
#define IFKP_FIRBUFLEN 4096

static const int ifkp_varicode[256][2] = {
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 27, 31 }, { 0, 0 }, { 28, 30 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 28, 0 }, { 11, 30 }, { 12, 30 }, { 13, 30 },
    { 14, 30 }, { 15, 30 }, { 16, 30 }, { 17, 30 },
    { 18, 30 }, { 19, 30 }, { 20, 30 }, { 21, 30 },
    { 27, 29 }, { 22, 30 }, { 27, 0 }, { 23, 30 },
    { 10, 30 }, { 1, 30 }, { 2, 30 }, { 3, 30 },
    { 4, 30 }, { 5, 30 }, { 6, 30 }, { 7, 30 },
    { 8, 30 }, { 9, 30 }, { 24, 30 }, { 25, 30 },
    { 26, 30 }, { 0, 31 }, { 27, 30 }, { 28, 29 },
    { 0, 29 }, { 1, 29 }, { 2, 29 }, { 3, 29 },
    { 4, 29 }, { 5, 29 }, { 6, 29 }, { 7, 29 },
    { 8, 29 }, { 9, 29 }, { 10, 29 }, { 11, 29 },
    { 12, 29 }, { 13, 29 }, { 14, 29 }, { 15, 29 },
    { 16, 29 }, { 17, 29 }, { 18, 29 }, { 19, 29 },
    { 20, 29 }, { 21, 29 }, { 22, 29 }, { 23, 29 },
    { 24, 29 }, { 25, 29 }, { 26, 29 }, { 1, 31 },
    { 2, 31 }, { 3, 31 }, { 4, 31 }, { 5, 31 },
    { 9, 31 }, { 1, 0 }, { 2, 0 }, { 3, 0 },
    { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 },
    { 8, 0 }, { 9, 0 }, { 10, 0 }, { 11, 0 },
    { 12, 0 }, { 13, 0 }, { 14, 0 }, { 15, 0 },
    { 16, 0 }, { 17, 0 }, { 18, 0 }, { 19, 0 },
    { 20, 0 }, { 21, 0 }, { 22, 0 }, { 23, 0 },
    { 24, 0 }, { 25, 0 }, { 26, 0 }, { 6, 31 },
    { 7, 31 }, { 8, 31 }, { 0, 30 }, { 28, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 14, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 12, 31 }, { 10, 31 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 13, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 11, 31 },
    { 12, 31 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }
};

static const int ifkp_varidecode[29 * 32] = {
    0, 97, 98, 99, 100, 101, 102, 103,
    104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119,
    120, 121, 122, 46, 32, 64, 126, 61,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 65, 49, 91,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 66, 50, 92,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 67, 51, 93,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 68, 52, 94,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 69, 53, 95,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 70, 54, 123,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 71, 55, 124,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 72, 56, 125,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 73, 57, 96,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 74, 48, 177,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 75, 33, 247,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 76, 34, 176,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 77, 35, 215,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 78, 36, 163,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 79, 37, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 80, 38, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 81, 39, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 82, 40, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 83, 41, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 84, 42, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 85, 43, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 86, 45, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 87, 47, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 88, 58, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 89, 59, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 90, 60, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 44, 62, 8,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 63, 10, 127
};

static double ifkp_blackman(double x)
{
    return 0.42 - 0.50 * cos(2 * M_PI * x) +
        0.08 * cos(4 * M_PI * x);
}

static double ifkp_sinc(double x)
{
    if (fabs(x) < 1e-10)
        return 1.0;
    return sin(M_PI * x) / (M_PI * x);
}

static double ifkp_hamming(double x)
{
    return 0.54 - 0.46 * cos(2.0 * M_PI * x);
}

static void ifkp_bp_fir(double *taps, int len, double f1,
    double f2)
{
    int i;

    for (i = 0; i < len; i++) {
        double t = (double)i - (double)(len - 1) / 2.0;
        double h = (double)i / (double)(len - 1);

        taps[i] = (2.0 * f2 * ifkp_sinc(2.0 * f2 * t) -
            2.0 * f1 * ifkp_sinc(2.0 * f1 * t)) *
            ifkp_hamming(h);
    }
}

static double ifkp_mac(const double *a, const double *b,
    unsigned int size)
{
    double sum = 0.0, sum2 = 0.0, sum3 = 0.0, sum4 = 0.0;

    for (; size > 3; size -= 4, a += 4, b += 4) {
        sum += a[0] * b[0];
        sum2 += a[1] * b[1];
        sum3 += a[2] * b[2];
        sum4 += a[3] * b[3];
    }
    for (; size; size--, a++, b++)
        sum += (*a) * (*b);
    return sum + sum2 + sum3 + sum4;
}

typedef struct {
    int length;
    int pointer;
    int counter;
    double *taps;
    double buf[IFKP_FIRBUFLEN];
} ifkp_fir;

static int ifkp_fir_init(ifkp_fir *f, int len)
{
    int i;

    f->taps = (double *)malloc((size_t)len * sizeof(double));
    if (f->taps == NULL)
        return -1;
    for (i = 0; i < IFKP_FIRBUFLEN; i++)
        f->buf[i] = 0.0;
    f->length = len;
    f->pointer = len;
    f->counter = 0;
    return 0;
}

static void ifkp_fir_free(ifkp_fir *f)
{
    free(f->taps);
    f->taps = NULL;
}

static void ifkp_fir_bandpass(ifkp_fir *f, double f1, double f2)
{
    ifkp_bp_fir(f->taps, f->length, f1, f2);
}

static double ifkp_fir_irun(ifkp_fir *f, double in)
{
    double out;

    f->buf[f->pointer] = in;
    out = ifkp_mac(&f->buf[f->pointer - f->length], f->taps,
        (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == IFKP_FIRBUFLEN) {
        memmove(f->buf, f->buf + IFKP_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(double));
        f->pointer = f->length;
    }
    return out;
}

typedef struct {
    int len;
    int ptr;
    int empty;
    double out;
    double buf[64];
} ifkp_movavg;

static void ifkp_movavg_setlen(ifkp_movavg *a, int len)
{
    a->len = len;
    a->empty = 1;
}

static void ifkp_movavg_reset(ifkp_movavg *a)
{
    a->empty = 1;
}

static double ifkp_movavg_run(ifkp_movavg *a, double v)
{
    int i;

    if (a->empty) {
        a->empty = 0;
        a->out = 0;
        for (i = 0; i < a->len; i++) {
            a->buf[i] = v;
            a->out += v;
        }
        a->ptr = 0;
        return v;
    }
    a->out = a->out - a->buf[a->ptr] + v;
    a->buf[a->ptr] = v;
    if (++a->ptr >= a->len)
        a->ptr = 0;
    return a->out / a->len;
}

struct fldi_ifkp {
    fldi_ifkp_config_t cfg;
    double frequency;
    double bandwidth;
    double txlevel;
    int basetone;
    int send_symlen;
    ifkp_fir rxfilter;
    fldi_fft_cc_t *fft;
    fldi_complex_f *fftin;
    fldi_complex_f *fftout;
    ifkp_movavg snfilt;
    ifkp_movavg binfilt[IFKP_NUMBINS];
    double rx_stream[IFKP_FFTSIZE + IFKP_SHIFT];
    double a_blackman[IFKP_FFTSIZE];
    double tones[IFKP_NUMBINS];
    int nibbles[199];
    int bkptr;
    int peak;
    int prev_peak;
    int last_peak;
    int peak_counter;
    int prev_symbol;
    int curr_nibble;
    int prev_nibble;
    double metric;
    int tone;
    int prevtone;
    double txphase;
    int send_bot;
};

void fldi_ifkp_default_config(fldi_ifkp_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->variant = FLDI_IFKP_BAUD10;
    cfg->center_hz = 1500.0f;
    cfg->txlevel_db = -3.0f;
    cfg->squelch_on = 0;
    cfg->squelch_level = 5.0;
}

int fldi_ifkp_native_rate(fldi_ifkp_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_IFKP_VARIANT_COUNT)
        return -1;
    return IFKP_RATE;
}

static int ifkp_valid(const fldi_ifkp_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->variant < 0 ||
        cfg->variant >= FLDI_IFKP_VARIANT_COUNT)
        return 0;
    if (!(cfg->center_hz >= 0.0f && cfg->center_hz <= 4000.0f))
        return 0;
    return 1;
}

static void ifkp_set_freq(fldi_ifkp_t *m, double f)
{
    float lo, hi;

    m->frequency = f;
    if (m->frequency < 100 + 0.5 * m->bandwidth)
        m->frequency = 100 + 0.5 * m->bandwidth;
    if (m->frequency > 3900 - 0.5 * m->bandwidth)
        m->frequency = 3900 - 0.5 * m->bandwidth;
    m->basetone = (int)ceil((m->frequency - m->bandwidth / 2.0) *
        IFKP_SYMLEN / IFKP_RATE);
    lo = (float)(m->frequency - 0.75 * m->bandwidth);
    hi = (float)(m->frequency + 0.75 * m->bandwidth);
    ifkp_fir_bandpass(&m->rxfilter, lo / IFKP_RATE,
        hi / IFKP_RATE);
}

static void ifkp_build(fldi_ifkp_t *m)
{
    int i;

    m->bandwidth = 33 * IFKP_SPACING * IFKP_RATE / IFKP_SYMLEN;
    if (m->cfg.variant == FLDI_IFKP_BAUD05)
        m->send_symlen = IFKP_SYMLEN * 2;
    else if (m->cfg.variant == FLDI_IFKP_BAUD20)
        m->send_symlen = IFKP_SYMLEN / 2;
    else
        m->send_symlen = IFKP_SYMLEN;
    for (i = 0; i < 199; i++) {
        int nibble = (int)floor(0.5 + (i - 99.0) / IFKP_SPACING);

        if (nibble < 0)
            nibble += 33;
        if (nibble > 32)
            nibble -= 33;
        nibble--;
        m->nibbles[i] = nibble;
    }
    for (i = 0; i < IFKP_FFTSIZE; i++)
        m->a_blackman[i] =
            ifkp_blackman(1.0 * i / IFKP_FFTSIZE);
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    ifkp_set_freq(m, m->cfg.center_hz);
}

static void ifkp_rx_reset(fldi_ifkp_t *m)
{
    int i;

    m->bkptr = 0;
    m->peak_counter = 0;
    m->peak = 0;
    m->last_peak = 0;
    m->prev_peak = -1;
    m->prev_symbol = -1000;
    m->curr_nibble = 0;
    m->prev_nibble = 0;
    m->metric = 0.0;
    memset(m->rx_stream, 0, sizeof(m->rx_stream));
    for (i = 0; i < IFKP_NUMBINS; i++) {
        m->tones[i] = 0.0;
        ifkp_movavg_setlen(&m->binfilt[i], 3);
    }
    ifkp_movavg_reset(&m->snfilt);
    for (i = 0; i < IFKP_FIRBUFLEN; i++)
        m->rxfilter.buf[i] = 0.0;
    m->rxfilter.pointer = m->rxfilter.length;
    m->rxfilter.counter = 0;
    ifkp_set_freq(m, m->cfg.center_hz);
}

fldi_ifkp_t *fldi_ifkp_alloc(const fldi_ifkp_config_t *cfg)
{
    fldi_ifkp_config_t use;
    fldi_ifkp_t *m;
    int i;

    if (cfg == NULL) {
        fldi_ifkp_default_config(&use);
        cfg = &use;
    }
    if (!ifkp_valid(cfg))
        return NULL;
    m = (fldi_ifkp_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    if (ifkp_fir_init(&m->rxfilter, 129) != 0) {
        free(m);
        return NULL;
    }
    m->fft = fldi_fft_cc_alloc(IFKP_FFTSIZE);
    if (m->fft == NULL) {
        ifkp_fir_free(&m->rxfilter);
        free(m);
        return NULL;
    }
    m->fftin = (fldi_complex_f *)malloc(IFKP_FFTSIZE *
        sizeof(*m->fftin));
    m->fftout = (fldi_complex_f *)malloc(IFKP_FFTSIZE *
        sizeof(*m->fftout));
    if (m->fftin == NULL || m->fftout == NULL) {
        free(m->fftin);
        free(m->fftout);
        fldi_fft_cc_free(m->fft);
        ifkp_fir_free(&m->rxfilter);
        free(m);
        return NULL;
    }
    ifkp_movavg_setlen(&m->snfilt, 64);
    for (i = 0; i < IFKP_NUMBINS; i++)
        ifkp_movavg_setlen(&m->binfilt[i], 4);
    ifkp_build(m);
    ifkp_rx_reset(m);
    m->tone = 0;
    m->prevtone = 0;
    m->txphase = 0;
    m->send_bot = 1;
    return m;
}

void fldi_ifkp_free(fldi_ifkp_t *m)
{
    if (m == NULL)
        return;
    free(m->fftin);
    free(m->fftout);
    fldi_fft_cc_free(m->fft);
    ifkp_fir_free(&m->rxfilter);
    free(m);
}

int fldi_ifkp_apply_config(fldi_ifkp_t *m,
    const fldi_ifkp_config_t *cfg)
{
    if (m == NULL || !ifkp_valid(cfg))
        return -1;
    m->cfg = *cfg;
    ifkp_build(m);
    ifkp_rx_reset(m);
    m->tone = 0;
    m->prevtone = 0;
    m->txphase = 0;
    m->send_bot = 1;
    return 0;
}

void fldi_ifkp_reset_rx(fldi_ifkp_t *m)
{
    if (m == NULL)
        return;
    ifkp_rx_reset(m);
}

static void ifkp_process_symbol(fldi_ifkp_t *m, int sym,
    char *out, int cap, int *produced)
{
    int nibble = sym - m->prev_symbol;
    int curr_ch = -1;

    if (nibble < -99 || nibble > 99) {
        m->prev_symbol = sym;
        return;
    }
    nibble = m->nibbles[nibble + 99];
    if (nibble >= 0) {
        m->curr_nibble = nibble;
        if (m->prev_nibble < 29 && m->curr_nibble < 29)
            curr_ch = ifkp_varidecode[m->prev_nibble];
        else if (m->prev_nibble < 29 && m->curr_nibble > 28 &&
            m->curr_nibble < 32)
            curr_ch = ifkp_varidecode[m->prev_nibble * 32 +
                m->curr_nibble];
        if (curr_ch > 0 &&
            m->metric >= m->cfg.squelch_level) {
            if (*produced < cap)
                out[*produced] = (char)curr_ch;
            (*produced)++;
        }
        m->prev_nibble = m->curr_nibble;
    }
    m->prev_symbol = sym;
}

static void ifkp_process_tones(fldi_ifkp_t *m,
    const fldi_complex_f *bins, char *out, int cap,
    int *produced)
{
    int firstbin = (int)(m->frequency * IFKP_SYMLEN /
        IFKP_RATE - IFKP_NUMBINS / 2);
    double max = 0;
    int peak = IFKP_NUMBINS / 2;
    int i;
    double mins[3];
    double min = 3.0e8;
    double sigval;
    double s2n;

    mins[0] = 1.0e8;
    mins[1] = 1.0e8;
    mins[2] = 1.0e8;
    for (i = 0; i < IFKP_NUMBINS; i++) {
        double val = (double)bins[i + firstbin].re *
            (double)bins[i + firstbin].re +
            (double)bins[i + firstbin].im *
            (double)bins[i + firstbin].im;
        double temp;

        m->tones[i] = ifkp_movavg_run(&m->binfilt[i], val);
        if (m->tones[i] > max) {
            max = m->tones[i];
            peak = i;
        }
        mins[2] = m->tones[i];
        temp = mins[0] + mins[1] + mins[2];
        mins[0] = mins[1];
        mins[1] = mins[2];
        if (temp < min)
            min = temp;
    }
    {
        int lo = peak - 1 < 0 ? 0 : peak - 1;
        int hi = peak + 1 >= IFKP_NUMBINS ? IFKP_NUMBINS - 1 :
            peak + 1;

        sigval = m->tones[lo] + m->tones[peak] + m->tones[hi];
    }
    if (min == 0)
        min = 1e-10;
    s2n = 10 * log10(ifkp_movavg_run(&m->snfilt, sigval / min)) -
        36.0;
    if (s2n <= 0)
        m->metric = 2 * (25 + s2n);
    if (s2n > 0)
        m->metric = 50 * (1 + s2n / 45);
    if (m->metric < 0)
        m->metric = 0;
    else if (m->metric > 100)
        m->metric = 100;
    if (peak == m->prev_peak)
        m->peak_counter++;
    else
        m->peak_counter = 0;
    if (m->peak_counter >= 4 && peak != m->last_peak &&
        (m->metric >= m->cfg.squelch_level ||
        !m->cfg.squelch_on)) {
        ifkp_process_symbol(m, peak, out, cap, produced);
        m->peak_counter = 0;
        m->last_peak = peak;
    }
    m->prev_peak = peak;
}

int fldi_ifkp_rx_feed(fldi_ifkp_t *m, const float *samples,
    int n, char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        double val = ifkp_fir_irun(&m->rxfilter, samples[i]);

        m->rx_stream[IFKP_FFTSIZE + m->bkptr] = val;
        m->bkptr++;
        if (m->bkptr == IFKP_SHIFT) {
            int k;

            m->bkptr = 0;
            memmove(m->rx_stream,
                &m->rx_stream[IFKP_SHIFT],
                IFKP_FFTSIZE * sizeof(*m->rx_stream));
            for (k = 0; k < IFKP_FFTSIZE; k++) {
                double d = m->rx_stream[k] * m->a_blackman[k];

                m->fftin[k].re = (float)d;
                m->fftin[k].im = (float)d;
            }
            fldi_fft_cc_forward(m->fft, m->fftin, m->fftout);
            ifkp_process_tones(m, m->fftout, out, cap,
                &produced);
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_ifkp_rx_max_chars(const fldi_ifkp_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / IFKP_SHIFT + 16;
}

static int ifkp_send_tone(fldi_ifkp_t *m, int tone, float *out,
    int cap)
{
    double phaseincr;
    double frequency;
    int i;

    frequency = (m->basetone + tone * IFKP_SPACING) *
        IFKP_RATE / IFKP_SYMLEN;
    phaseincr = 2.0 * M_PI * frequency / IFKP_RATE;
    m->prevtone = tone;
    if (cap < m->send_symlen)
        return -2;
    for (i = 0; i < m->send_symlen; i++) {
        double v = cos(m->txphase) * m->txlevel;

        m->txphase -= phaseincr;
        if (m->txphase < 0)
            m->txphase += IFKP_TWOPI;
        if (v > 0.95)
            v = 0.95;
        else if (v < -0.95)
            v = -0.95;
        out[i] = (float)v;
    }
    return m->send_symlen;
}

static int ifkp_send_symbol(fldi_ifkp_t *m, int sym, float *out,
    int cap)
{
    m->tone = (m->prevtone + sym + IFKP_OFFSET) % 33;
    return ifkp_send_tone(m, m->tone, out, cap);
}

static int ifkp_send_char(fldi_ifkp_t *m, int ch, float *out,
    int cap)
{
    int total = 0, n;

    if (ch <= 0)
        return ifkp_send_symbol(m, 0, out, cap);
    n = ifkp_send_symbol(m, ifkp_varicode[ch][0], out + total,
        cap - total);
    if (n < 0)
        return n;
    total += n;
    if (ifkp_varicode[ch][1] > 28) {
        n = ifkp_send_symbol(m, ifkp_varicode[ch][1],
            out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
    }
    return total;
}

int fldi_ifkp_tx_begin(fldi_ifkp_t *m, float *out, int cap)
{
    int total = 0, i;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < 2; i++) {
        int n = ifkp_send_char(m, 0, out + total, cap - total);

        if (n < 0)
            return n;
        total += n;
    }
    m->send_bot = 0;
    return total;
}

int fldi_ifkp_tx_putc(fldi_ifkp_t *m, int c, float *out,
    int cap)
{
    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return ifkp_send_char(m, c, out, cap);
}

int fldi_ifkp_tx_idle(fldi_ifkp_t *m, float *out, int cap)
{
    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return ifkp_send_char(m, 0, out, cap);
}

int fldi_ifkp_tx_end(fldi_ifkp_t *m, float *out, int cap)
{
    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return ifkp_send_char(m, 0, out, cap);
}

int fldi_ifkp_tx_begin_span(const fldi_ifkp_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->send_symlen;
}

int fldi_ifkp_tx_char_span(const fldi_ifkp_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->send_symlen;
}

int fldi_ifkp_tx_idle_span(const fldi_ifkp_t *m)
{
    if (m == NULL)
        return -1;
    return m->send_symlen;
}

int fldi_ifkp_tx_end_span(const fldi_ifkp_t *m)
{
    if (m == NULL)
        return -1;
    return m->send_symlen;
}
