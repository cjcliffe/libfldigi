/* Copyright (c) 2006-2014 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * THROB modem ported from FLDigi 4.1.23: src/throb/throb.cxx,
 * src/filters/filters.cxx, src/filters/fftfilt.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include <fldigi/throb.h>
#include <fldigi/fftfilt.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define THROB_TWOPI (2.0 * M_PI)
#define THROB_RATE 8000
#define THROB_DOWN 32
#define THROB_FIRBUFLEN 4096
#define THROB_MAX_SYMLEN 256
#define THROB_MAX_TONES 55
#define THROB_PRE 5

static const int throb_pairs[45][2] = {
    { 5, 5 }, { 4, 5 }, { 1, 2 }, { 1, 3 }, { 1, 4 },
    { 4, 6 }, { 1, 5 }, { 1, 6 }, { 1, 7 }, { 3, 7 },
    { 1, 8 }, { 2, 3 }, { 2, 4 }, { 2, 8 }, { 2, 5 },
    { 5, 6 }, { 2, 6 }, { 2, 9 }, { 3, 4 }, { 3, 5 },
    { 1, 9 }, { 3, 6 }, { 8, 9 }, { 3, 8 }, { 3, 3 },
    { 2, 2 }, { 1, 1 }, { 3, 9 }, { 4, 7 }, { 4, 8 },
    { 4, 9 }, { 5, 7 }, { 5, 8 }, { 5, 9 }, { 6, 7 },
    { 6, 8 }, { 6, 9 }, { 7, 8 }, { 7, 9 }, { 8, 8 },
    { 7, 7 }, { 6, 6 }, { 4, 4 }, { 9, 9 }, { 2, 7 }
};

static const int throbx_pairs[55][2] = {
    { 6, 11 }, { 1, 6 }, { 2, 6 }, { 2, 5 }, { 2, 7 },
    { 2, 8 }, { 5, 6 }, { 2, 9 }, { 2, 10 }, { 4, 8 },
    { 4, 6 }, { 2, 11 }, { 3, 4 }, { 3, 5 }, { 3, 6 },
    { 6, 9 }, { 6, 10 }, { 3, 7 }, { 3, 8 }, { 3, 9 },
    { 6, 8 }, { 6, 7 }, { 3, 10 }, { 3, 11 }, { 4, 5 },
    { 4, 7 }, { 4, 9 }, { 4, 10 }, { 1, 2 }, { 1, 3 },
    { 1, 4 }, { 1, 5 }, { 1, 7 }, { 1, 8 }, { 1, 9 },
    { 1, 10 }, { 2, 3 }, { 2, 4 }, { 4, 11 }, { 5, 7 },
    { 5, 8 }, { 5, 9 }, { 5, 10 }, { 5, 11 }, { 7, 8 },
    { 7, 9 }, { 7, 10 }, { 7, 11 }, { 8, 9 }, { 8, 10 },
    { 8, 11 }, { 9, 10 }, { 9, 11 }, { 10, 11 }, { 1, 11 }
};

static const unsigned char throb_charset[45] = {
    0, 'A', 'B', 'C', 'D', 0, 'F', 'G', 'H', 'I',
    'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S',
    'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '1', '2', '3',
    '4', '5', '6', '7', '8', '9', '0', ',', '.', '\'',
    '/', ')', '(', 'E', ' '
};

static const unsigned char throbx_charset[55] = {
    0, ' ', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H',
    'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R',
    'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '1', '2',
    '3', '4', '5', '6', '7', '8', '9', '0', ',', '.',
    '\'', '/', ')', '(', '#', '"', '+', '-', ';', ':',
    '?', '!', '@', '=', '\n'
};

static const double throb_nar[9] = {
    -32.0, -24.0, -16.0, -8.0, 0.0, 8.0, 16.0, 24.0, 32.0
};

static const double throb_wid[9] = {
    -64.0, -48.0, -32.0, -16.0, 0.0, 16.0, 32.0, 48.0, 64.0
};

static const double throbx_nar[11] = {
    -39.0625, -31.25, -23.4375, -15.625, -7.8125, 0.0, 7.8125,
    15.625, 23.4375, 31.25, 39.0625
};

static const double throbx_wid[11] = {
    -78.125, -62.5, -46.875, -31.25, -15.625, 0.0, 15.625,
    31.25, 46.875, 62.5, 78.125
};

static double throb_sinc(double x)
{
    if (fabs(x) < 1e-10)
        return 1.0;
    return sin(M_PI * x) / (M_PI * x);
}

static double throb_cosc(double x)
{
    if (fabs(x) < 1e-10)
        return 0.0;
    return (1.0 - cos(M_PI * x)) / (M_PI * x);
}

static double throb_hamming(double x)
{
    return 0.54 - 0.46 * cos(2.0 * M_PI * x);
}

static void throb_bp_fir(double *taps, int len, int hilbert,
    double f1, double f2)
{
    int i;

    for (i = 0; i < len; i++) {
        double t = (double)i - (double)(len - 1) / 2.0;
        double h = (double)i / (double)(len - 1);
        double x;

        if (!hilbert) {
            x = (2.0 * f2 * throb_sinc(2.0 * f2 * t) -
                2.0 * f1 * throb_sinc(2.0 * f1 * t)) *
                throb_hamming(h);
        } else {
            x = (2.0 * f2 * throb_cosc(2.0 * f2 * t) -
                2.0 * f1 * throb_cosc(2.0 * f1 * t)) *
                throb_hamming(h);
            x = -x;
        }
        taps[i] = x;
    }
}

static double throb_mac(const double *a, const double *b,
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
    double re;
    double im;
} throb_cmplx;

typedef struct {
    int length;
    int pointer;
    double *itaps;
    double *qtaps;
    double ibuf[THROB_FIRBUFLEN];
    double qbuf[THROB_FIRBUFLEN];
} throb_hilb;

static int throb_hilb_init(throb_hilb *f, int len)
{
    int i;

    f->itaps = (double *)malloc((size_t)len * sizeof(double));
    f->qtaps = (double *)malloc((size_t)len * sizeof(double));
    if (f->itaps == NULL || f->qtaps == NULL) {
        free(f->itaps);
        free(f->qtaps);
        f->itaps = NULL;
        f->qtaps = NULL;
        return -1;
    }
    for (i = 0; i < THROB_FIRBUFLEN; i++)
        f->ibuf[i] = f->qbuf[i] = 0.0;
    throb_bp_fir(f->itaps, len, 0, 0.05, 0.45);
    throb_bp_fir(f->qtaps, len, 1, 0.05, 0.45);
    f->length = len;
    f->pointer = len;
    return 0;
}

static void throb_hilb_free(throb_hilb *f)
{
    free(f->itaps);
    free(f->qtaps);
    f->itaps = NULL;
    f->qtaps = NULL;
}

static void throb_hilb_run(throb_hilb *f, double in, throb_cmplx *out)
{
    f->ibuf[f->pointer] = in;
    f->qbuf[f->pointer] = in;
    out->re = throb_mac(&f->ibuf[f->pointer - f->length],
        f->itaps, (unsigned int)f->length);
    out->im = throb_mac(&f->qbuf[f->pointer - f->length],
        f->qtaps, (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == THROB_FIRBUFLEN) {
        memmove(f->ibuf, f->ibuf + THROB_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(double));
        memmove(f->qbuf, f->qbuf + THROB_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(double));
        f->pointer = f->length;
    }
}

typedef struct {
    int len;
    int ptr;
    int empty;
    double out;
    double *buf;
} throb_movavg;

static int throb_movavg_init(throb_movavg *a, int len)
{
    a->buf = (double *)malloc((size_t)len * sizeof(double));
    if (a->buf == NULL)
        return -1;
    a->len = len;
    a->ptr = 0;
    a->empty = 1;
    a->out = 0.0;
    return 0;
}

static void throb_movavg_free(throb_movavg *a)
{
    free(a->buf);
    a->buf = NULL;
}

static double throb_movavg_run(throb_movavg *a, double v)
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

static throb_cmplx throb_cmac(const throb_cmplx *a,
    const throb_cmplx *b, int ptr, int len)
{
    throb_cmplx z = { 0.0, 0.0 };
    int i;

    ptr %= len;
    for (i = 0; i < len; i++) {
        z.re += a[i].re * b[ptr].re - a[i].im * b[ptr].im;
        z.im += a[i].re * b[ptr].im + a[i].im * b[ptr].re;
        ptr = (ptr + 1) % len;
    }
    return z;
}

static double *throb_semi_pulse(int len)
{
    double *pulse = (double *)malloc((size_t)len *
        sizeof(double));
    int i, j;

    if (pulse == NULL)
        return NULL;
    for (i = 0; i < len; i++) {
        if (i < len / 5) {
            double x = M_PI * i / (len / 5.0);

            pulse[i] = 0.5 * (1 - cos(x));
        }
        if (i >= len / 5 && i < len * 4 / 5)
            pulse[i] = 1.0;
        if (i >= len * 4 / 5) {
            double x;

            j = i - len * 4 / 5;
            x = M_PI * j / (len / 5.0);
            pulse[i] = 0.5 * (1 + cos(x));
        }
    }
    return pulse;
}

static double *throb_full_pulse(int len)
{
    double *pulse = (double *)malloc((size_t)len *
        sizeof(double));
    int i;

    if (pulse == NULL)
        return NULL;
    for (i = 0; i < len; i++)
        pulse[i] = 0.5 * (1 - cos(2 * M_PI * i / len));
    return pulse;
}

static throb_cmplx *throb_mk_rxtone(double freq,
    const double *pulse, int len)
{
    throb_cmplx *tone = (throb_cmplx *)malloc(
        (size_t)(len / THROB_DOWN) * sizeof(*tone));
    int i;

    if (tone == NULL)
        return NULL;
    for (i = 0; i < len; i += THROB_DOWN) {
        double x = -2.0 * M_PI * freq * i / THROB_RATE;

        tone[i / THROB_DOWN].re = pulse[i] * cos(x);
        tone[i / THROB_DOWN].im = pulse[i] * sin(x);
    }
    return tone;
}

struct fldi_throb {
    fldi_throb_config_t cfg;
    int symlen;
    int rxsymlen;
    int num_tones;
    int num_chars;
    int is_x;
    int idlesym;
    int spacesym;
    double freqs[11];
    double bandwidth;
    double frequency;
    double txlevel;
    double *txpulse;
    throb_cmplx *rxtone[11];
    throb_cmplx symbol[THROB_MAX_SYMLEN];
    double syncbuf[THROB_MAX_SYMLEN];
    throb_hilb hilbert;
    throb_hilb syncfilt;
    fldi_fftfilt_t *fftfilter;
    throb_movavg snfilter;
    double phaseacc;
    double metric;
    double rxcntr;
    int symptr;
    int waitsync;
    int deccntr;
    int shift;
    int lastchar;
    int preamble;
    float bwfrac;
};

void fldi_throb_default_config(fldi_throb_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->variant = FLDI_THROB_T4;
    cfg->center_hz = 1500.0f;
    cfg->reverse = 0;
    cfg->txlevel_db = -3.0f;
    cfg->rx_lowercase = 0;
    cfg->squelch_on = 0;
    cfg->squelch_level = 5.0;
    cfg->afc_on = 1;
}

int fldi_throb_native_rate(fldi_throb_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_THROB_VARIANT_COUNT)
        return -1;
    return THROB_RATE;
}

static double throb_clamp_freq(fldi_throb_t *m, double f)
{
    double lo = m->bandwidth / 2.0;
    double hi = 3000.0 - m->bandwidth / 2.0;

    if (f < lo)
        return lo;
    if (f > hi)
        return hi;
    return f;
}

static void throb_reset_syms(fldi_throb_t *m)
{
    if (m->is_x) {
        m->idlesym = 0;
        m->spacesym = 1;
    } else {
        m->idlesym = 0;
        m->spacesym = 44;
    }
}

static void throb_flip_syms(fldi_throb_t *m)
{
    if (!m->is_x)
        return;
    if (m->idlesym == 0) {
        m->idlesym = 1;
        m->spacesym = 0;
    } else {
        m->idlesym = 0;
        m->spacesym = 1;
    }
}

static int throb_valid(const fldi_throb_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->variant < 0 ||
        cfg->variant >= FLDI_THROB_VARIANT_COUNT)
        return 0;
    if (!(cfg->center_hz >= 0.0f && cfg->center_hz <= 3000.0f))
        return 0;
    return 1;
}

static void throb_build(fldi_throb_t *m)
{
    const double *fp;
    int i, full;
    double bw;

    m->is_x = m->cfg.variant >= FLDI_THROB_TX1;
    switch (m->cfg.variant) {
    case FLDI_THROB_T1:
    case FLDI_THROB_TX1:
        m->symlen = 8192;
        break;
    case FLDI_THROB_T2:
    case FLDI_THROB_TX2:
        m->symlen = 4096;
        break;
    default:
        m->symlen = 2048;
        break;
    }
    full = m->symlen == 2048;
    if (m->is_x) {
        m->num_tones = 11;
        m->num_chars = 55;
        fp = full ? throbx_wid : throbx_nar;
        bw = (full ? 94.0 : 47.0) / THROB_RATE;
    } else {
        m->num_tones = 9;
        m->num_chars = 45;
        fp = full ? throb_wid : throb_nar;
        bw = (full ? 72.0 : 36.0) / THROB_RATE;
    }
    for (i = 0; i < m->num_tones; i++)
        m->freqs[i] = fp[i];
    m->bandwidth = fp[m->num_tones - 1] - fp[0];
    free(m->txpulse);
    m->txpulse = full ? throb_full_pulse(m->symlen) :
        throb_semi_pulse(m->symlen);
    for (i = 0; i < 11; i++) {
        free(m->rxtone[i]);
        m->rxtone[i] = NULL;
    }
    if (m->txpulse != NULL) {
        for (i = 0; i < m->num_tones; i++)
            m->rxtone[i] = throb_mk_rxtone(m->freqs[i],
                m->txpulse, m->symlen);
    }
    m->rxsymlen = m->symlen / THROB_DOWN;
    m->bwfrac = (float)bw;
    fldi_fftfilt_create_lpf(m->fftfilter, (float)bw);
    {
        double *sp = full ?
            throb_full_pulse(m->rxsymlen) :
            throb_semi_pulse(m->rxsymlen);

        throb_hilb_free(&m->syncfilt);
        if (throb_hilb_init(&m->syncfilt, m->rxsymlen) == 0 &&
            sp != NULL) {
            for (i = 0; i < m->rxsymlen; i++) {
                m->syncfilt.itaps[i] = sp[i];
                m->syncfilt.qtaps[i] = 0.0;
            }
        }
        free(sp);
    }
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    m->frequency = throb_clamp_freq(m, m->cfg.center_hz);
}

static void throb_rx_reset(fldi_throb_t *m)
{
    int i;

    m->rxcntr = (double)m->rxsymlen;
    m->waitsync = 1;
    m->deccntr = 0;
    m->symptr = 0;
    m->shift = 0;
    m->lastchar = 0;
    m->phaseacc = 0.0;
    m->metric = 0.0;
    for (i = 0; i < THROB_MAX_SYMLEN; i++) {
        m->symbol[i].re = 0.0;
        m->symbol[i].im = 0.0;
        m->syncbuf[i] = 0.0;
    }
    for (i = 0; i < THROB_FIRBUFLEN; i++) {
        m->hilbert.ibuf[i] = 0.0;
        m->hilbert.qbuf[i] = 0.0;
        m->syncfilt.ibuf[i] = 0.0;
        m->syncfilt.qbuf[i] = 0.0;
    }
    m->hilbert.pointer = m->hilbert.length;
    m->syncfilt.pointer = m->syncfilt.length;
    throb_movavg_free(&m->snfilter);
    throb_movavg_init(&m->snfilter, 16);
    fldi_fftfilt_create_lpf(m->fftfilter, m->bwfrac);
    throb_reset_syms(m);
    m->frequency = throb_clamp_freq(m, m->cfg.center_hz);
}

fldi_throb_t *fldi_throb_alloc(const fldi_throb_config_t *cfg)
{
    fldi_throb_config_t use;
    fldi_throb_t *m;
    int i;

    if (cfg == NULL) {
        fldi_throb_default_config(&use);
        cfg = &use;
    }
    if (!throb_valid(cfg))
        return NULL;
    m = (fldi_throb_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    m->fftfilter = fldi_fftfilt_alloc(8192);
    if (m->fftfilter == NULL) {
        free(m);
        return NULL;
    }
    if (throb_hilb_init(&m->hilbert, 37) != 0) {
        fldi_fftfilt_free(m->fftfilter);
        free(m);
        return NULL;
    }
    m->syncfilt.itaps = NULL;
    m->syncfilt.qtaps = NULL;
    if (throb_movavg_init(&m->snfilter, 16) != 0) {
        throb_hilb_free(&m->hilbert);
        fldi_fftfilt_free(m->fftfilter);
        free(m);
        return NULL;
    }
    throb_build(m);
    if (m->txpulse == NULL) {
        throb_movavg_free(&m->snfilter);
        throb_hilb_free(&m->hilbert);
        throb_hilb_free(&m->syncfilt);
        fldi_fftfilt_free(m->fftfilter);
        free(m);
        return NULL;
    }
    for (i = 0; i < m->num_tones; i++) {
        if (m->rxtone[i] == NULL) {
            for (i = 0; i < 11; i++)
                free(m->rxtone[i]);
            free(m->txpulse);
            throb_movavg_free(&m->snfilter);
            throb_hilb_free(&m->hilbert);
            throb_hilb_free(&m->syncfilt);
            fldi_fftfilt_free(m->fftfilter);
            free(m);
            return NULL;
        }
    }
    throb_rx_reset(m);
    m->preamble = 4;
    return m;
}

void fldi_throb_free(fldi_throb_t *m)
{
    int i;

    if (m == NULL)
        return;
    for (i = 0; i < 11; i++)
        free(m->rxtone[i]);
    free(m->txpulse);
    throb_movavg_free(&m->snfilter);
    throb_hilb_free(&m->hilbert);
    throb_hilb_free(&m->syncfilt);
    fldi_fftfilt_free(m->fftfilter);
    free(m);
}

int fldi_throb_apply_config(fldi_throb_t *m,
    const fldi_throb_config_t *cfg)
{
    if (m == NULL || !throb_valid(cfg))
        return -1;
    m->cfg = *cfg;
    throb_build(m);
    throb_rx_reset(m);
    m->preamble = 4;
    return 0;
}

void fldi_throb_reset_rx(fldi_throb_t *m)
{
    if (m == NULL)
        return;
    throb_rx_reset(m);
}

static double throb_hilb_irun(throb_hilb *f, double in)
{
    double out;

    f->ibuf[f->pointer] = in;
    out = throb_mac(&f->ibuf[f->pointer - f->length],
        f->itaps, (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == THROB_FIRBUFLEN) {
        memmove(f->ibuf, f->ibuf + THROB_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(double));
        f->pointer = f->length;
    }
    return out;
}

static int throb_gated(fldi_throb_t *m)
{
    return m->cfg.squelch_on &&
        m->metric <= m->cfg.squelch_level;
}

static void throb_emit(fldi_throb_t *m, char *out, int cap,
    int *produced, int c)
{
    (void)m;
    if (*produced < cap)
        out[*produced] = (char)c;
    (*produced)++;
}

static void throb_show(fldi_throb_t *m, char *out, int cap,
    int *produced, int c)
{
    if (!throb_gated(m))
        throb_emit(m, out, cap, produced,
            m->cfg.rx_lowercase ? tolower(c) : c);
}

static void throb_decode(fldi_throb_t *m, char *out, int cap,
    int *produced, int tone1, int tone2)
{
    int i;

    if (!m->is_x) {
        if (m->shift) {
            if (tone1 == 0 && tone2 == 8)
                throb_show(m, out, cap, produced, '?');
            if (tone1 == 1 && tone2 == 7)
                throb_show(m, out, cap, produced, '@');
            if (tone1 == 2 && tone2 == 6)
                throb_show(m, out, cap, produced, '=');
            if (tone1 == 4 && tone2 == 4)
                throb_show(m, out, cap, produced, '\n');
            m->shift = 0;
            return;
        }
        if (tone1 == 3 && tone2 == 5) {
            m->shift = 1;
            return;
        }
        for (i = 0; i < m->num_chars; i++) {
            if (throb_pairs[i][0] == tone1 + 1 &&
                throb_pairs[i][1] == tone2 + 1) {
                throb_show(m, out, cap, produced,
                    throb_charset[i]);
                break;
            }
        }
        return;
    }
    for (i = 0; i < m->num_chars; i++) {
        if (throbx_pairs[i][0] == tone1 + 1 &&
            throbx_pairs[i][1] == tone2 + 1) {
            if (i == m->spacesym || i == m->idlesym) {
                if (m->lastchar != 0 && m->lastchar != ' ') {
                    throb_show(m, out, cap, produced,
                        throbx_charset[1]);
                    m->lastchar = ' ';
                } else
                    m->lastchar = 0;
                throb_flip_syms(m);
            } else {
                throb_show(m, out, cap, produced,
                    throbx_charset[i]);
                m->lastchar = throbx_charset[i];
            }
        }
    }
}

static int throb_findtones(fldi_throb_t *m, throb_cmplx *word,
    int *tone1, int *tone2)
{
    double max1, max2, signal, noise;
    int maxtone, i;

    max1 = 0;
    *tone1 = 0;
    for (i = 0; i < m->num_tones; i++) {
        if (hypot(word[i].re, word[i].im) > max1) {
            max1 = hypot(word[i].re, word[i].im);
            *tone1 = i;
        }
    }
    maxtone = *tone1;
    max2 = 0;
    *tone2 = 0;
    for (i = 0; i < m->num_tones; i++) {
        if (i == *tone1)
            continue;
        if (hypot(word[i].re, word[i].im) > max2) {
            max2 = hypot(word[i].re, word[i].im);
            *tone2 = i;
        }
    }
    if (!m->is_x && max1 > max2 * 2)
        *tone2 = *tone1;
    if (*tone1 > *tone2) {
        i = *tone1;
        *tone1 = *tone2;
        *tone2 = i;
    }
    signal = 0.0;
    noise = 0.0;
    for (i = 0; i < m->num_tones; i++) {
        if (i == *tone1 || i == *tone2)
            signal += hypot(word[i].re, word[i].im) / 2.0;
        else
            noise += hypot(word[i].re, word[i].im) /
                (m->num_tones - 2.0);
    }
    m->metric = throb_movavg_run(&m->snfilter,
        signal / (noise + 1e-6));
    return maxtone;
}

static void throb_rx_tick(fldi_throb_t *m, throb_cmplx in,
    char *out, int cap, int *produced)
{
    throb_cmplx rxword[11];
    int i, tone1, tone2, maxtone;

    m->symbol[m->symptr] = in;
    if (m->rxcntr > 0.0)
        return;
    for (i = 0; i < m->num_tones; i++)
        rxword[i] = throb_cmac(m->rxtone[i], m->symbol,
            m->symptr + 1, m->rxsymlen);
    maxtone = throb_findtones(m, rxword, &tone1, &tone2);
    if (m->cfg.reverse)
        throb_decode(m, out, cap, produced,
            m->num_tones - 1 - tone2,
            m->num_tones - 1 - tone1);
    else
        throb_decode(m, out, cap, produced, tone1, tone2);
    if (m->cfg.afc_on && !throb_gated(m)) {
        throb_cmplx z1 = rxword[maxtone];
        throb_cmplx z2 = throb_cmac(m->rxtone[maxtone],
            m->symbol, m->symptr + 2, m->rxsymlen);
        double re = z1.re * z2.re + z1.im * z2.im;
        double im = z1.re * z2.im - z1.im * z2.re;
        double f = atan2(im, re) /
            (2 * THROB_DOWN * M_PI / THROB_RATE);

        f -= m->freqs[maxtone];
        m->frequency = throb_clamp_freq(m, m->frequency +
            f / (m->num_tones - 1));
    }
    m->rxcntr = (double)m->rxsymlen;
    m->waitsync = 1;
}

static void throb_sync_tick(fldi_throb_t *m, throb_cmplx in)
{
    double mag = hypot(in.re, in.im);
    double f = throb_hilb_irun(&m->syncfilt, mag);
    double maxval = 0;
    int i, maxpos = 0;

    m->syncbuf[m->symptr] = f;
    if (m->waitsync == 0 || m->rxcntr > m->rxsymlen / 2.0)
        return;
    for (i = 0; i < m->rxsymlen; i++) {
        double v = m->syncbuf[(i + m->symptr + 1) %
            m->rxsymlen];

        if (v > maxval) {
            maxpos = i;
            maxval = v;
        }
    }
    m->rxcntr += (maxpos - m->rxsymlen / 2) /
        (m->num_tones - 1);
    m->waitsync = 0;
}

int fldi_throb_rx_feed(fldi_throb_t *m, const float *samples,
    int n, char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        throb_cmplx z, hz;
        fldi_complex_f fz;
        const fldi_complex_f *zp;
        int n_out, k;

        z.re = samples[i];
        z.im = samples[i];
        throb_hilb_run(&m->hilbert, z.re, &hz);
        {
            throb_cmplx nz;
            double c = cos(m->phaseacc);
            double s = sin(m->phaseacc);

            nz.re = c * hz.re - s * hz.im;
            nz.im = c * hz.im + s * hz.re;
            hz = nz;
        }
        m->phaseacc -= 2.0 * M_PI * m->frequency / THROB_RATE;
        if (m->phaseacc < 0)
            m->phaseacc += THROB_TWOPI;
        fz.re = (float)hz.re;
        fz.im = (float)hz.im;
        n_out = fldi_fftfilt_run(m->fftfilter, fz, &zp);
        for (k = 0; k < n_out; k++) {
            throb_cmplx tick;

            if (++m->deccntr < THROB_DOWN)
                continue;
            tick.re = zp[k].re;
            tick.im = zp[k].im;
            m->rxcntr -= 1.0;
            throb_sync_tick(m, tick);
            throb_rx_tick(m, tick, out, cap, &produced);
            m->symptr = (m->symptr + 1) % m->rxsymlen;
            m->deccntr = 0;
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_throb_rx_max_chars(const fldi_throb_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / THROB_DOWN + 300;
}

static int throb_send(fldi_throb_t *m, int symbol, float *out,
    int cap)
{
    int tone1, tone2;
    double w1, w2;
    int i;

    if (symbol < 0 || symbol >= m->num_chars)
        return 0;
    if (m->is_x) {
        tone1 = throbx_pairs[symbol][0] - 1;
        tone2 = throbx_pairs[symbol][1] - 1;
    } else {
        tone1 = throb_pairs[symbol][0] - 1;
        tone2 = throb_pairs[symbol][1] - 1;
    }
    if (m->cfg.reverse) {
        tone1 = (m->num_tones - 1) - tone1;
        tone2 = (m->num_tones - 1) - tone2;
    }
    w1 = 2.0 * M_PI * (m->frequency + m->freqs[tone1]) /
        THROB_RATE;
    w2 = 2.0 * M_PI * (m->frequency + m->freqs[tone2]) /
        THROB_RATE;
    if (cap < m->symlen)
        return -2;
    for (i = 0; i < m->symlen; i++) {
        double v = m->txpulse[i] *
            (sin(w1 * i) + sin(w2 * i)) / 2.0;

        v *= m->txlevel;
        if (v > 0.95)
            v = 0.95;
        else if (v < -0.95)
            v = -0.95;
        out[i] = (float)v;
    }
    return m->symlen;
}

static int throb_send_idle(fldi_throb_t *m, float *out, int cap)
{
    int n = throb_send(m, m->idlesym, out, cap);

    if (n >= 0)
        throb_flip_syms(m);
    return n;
}

int fldi_throb_tx_begin(fldi_throb_t *m, float *out, int cap)
{
    int total = 0, i;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < THROB_PRE - 1; i++) {
        int n = throb_send_idle(m, out + total, cap - total);

        if (n < 0)
            return n;
        total += n;
    }
    m->preamble = 0;
    return total;
}

int fldi_throb_tx_putc(fldi_throb_t *m, int c, float *out,
    int cap)
{
    int sym = -1, i, total = 0, n;
    const unsigned char *set;

    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (!m->is_x) {
        if (c == '?') {
            n = throb_send(m, 5, out + total, cap - total);
            if (n < 0)
                return n;
            total += n;
            n = throb_send(m, 20, out + total, cap - total);
            if (n < 0)
                return n;
            return total + n;
        }
        if (c == '@') {
            n = throb_send(m, 5, out + total, cap - total);
            if (n < 0)
                return n;
            total += n;
            n = throb_send(m, 13, out + total, cap - total);
            if (n < 0)
                return n;
            return total + n;
        }
        if (c == '-') {
            n = throb_send(m, 5, out + total, cap - total);
            if (n < 0)
                return n;
            total += n;
            n = throb_send(m, 9, out + total, cap - total);
            if (n < 0)
                return n;
            return total + n;
        }
        if (c == '\r')
            return 0;
        if (c == '\n') {
            n = throb_send(m, 5, out + total, cap - total);
            if (n < 0)
                return n;
            total += n;
            n = throb_send(m, 0, out + total, cap - total);
            if (n < 0)
                return n;
            return total + n;
        }
    }
    if (islower(c))
        c = toupper(c);
    set = m->is_x ? throbx_charset : throb_charset;
    for (i = 0; i < m->num_chars; i++) {
        if (c == set[i])
            sym = i;
    }
    if (sym == -1)
        c = ' ';
    if (c == ' ') {
        sym = m->spacesym;
        throb_flip_syms(m);
    }
    return throb_send(m, sym, out, cap);
}

int fldi_throb_tx_idle(fldi_throb_t *m, float *out, int cap)
{
    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return throb_send_idle(m, out, cap);
}

int fldi_throb_tx_end(fldi_throb_t *m, float *out, int cap)
{
    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return throb_send(m, m->idlesym, out, cap);
}

int fldi_throb_tx_begin_span(const fldi_throb_t *m)
{
    if (m == NULL)
        return -1;
    return (THROB_PRE - 1) * m->symlen;
}

int fldi_throb_tx_char_span(const fldi_throb_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->symlen;
}

int fldi_throb_tx_idle_span(const fldi_throb_t *m)
{
    if (m == NULL)
        return -1;
    return m->symlen;
}

int fldi_throb_tx_end_span(const fldi_throb_t *m)
{
    if (m == NULL)
        return -1;
    return m->symlen;
}
