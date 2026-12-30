/* Copyright (c) 2006-2009 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MFSK modem ported from FLDigi 4.1.23: src/mfsk/mfsk.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx, src/mfsk/interleave.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>

#include <fldigi/mfsk.h>

#define MFSK_MAX_SYMBOLS 32

static const char *mfsk_enc[256] = {
    "11101011100", "11101100000", "11101101000", "11101101100",
    "11101110000", "11101110100", "11101111000", "11101111100",
    "10101000", "11110000000", "11110100000", "11110101000",
    "11110101100", "10101100", "11110110000", "11110110100",
    "11110111000", "11110111100", "11111000000", "11111010000",
    "11111010100", "11111011000", "11111011100", "11111100000",
    "11111101000", "11111101100", "11111110000", "11111110100",
    "11111111000", "11111111100", "100000000000", "101000000000",
    "100", "111000000", "111111100", "1011011000",
    "1010101000", "1010100000", "1000000000", "110111100",
    "111110100", "111110000", "1010110100", "111100000",
    "10100000", "111011000", "111010100", "111101000",
    "11100000", "11110000", "101000000", "101010100",
    "101110100", "101100000", "101101100", "110100000",
    "110000000", "110101100", "111101100", "111111000",
    "1011000000", "111011100", "1010111100", "111010000",
    "1010000000", "10111100", "100000000", "11010100",
    "11011100", "10111000", "11111000", "101010000",
    "101011000", "11000000", "110110100", "101111100",
    "11110100", "11101000", "11111100", "11010000",
    "11101100", "110110000", "11011000", "10110100",
    "10110000", "101011100", "110101000", "101101000",
    "101110000", "101111000", "110111000", "1011101000",
    "1011010000", "1011101100", "1011010100", "1010110000",
    "1010101100", "10100", "1100000", "111000",
    "110100", "1000", "1010000", "1011000",
    "110000", "11000", "10000000", "1110000",
    "101100", "1000000", "11100", "10000",
    "1010100", "1111000", "100000", "101000",
    "1100", "111100", "1101100", "1101000",
    "1110100", "1011100", "1111100", "1011011100",
    "1010111000", "1011100000", "1011110000", "101010000000",
    "101010100000", "101010101000", "101010101100", "101010110000",
    "101010110100", "101010111000", "101010111100", "101011000000",
    "101011010000", "101011010100", "101011011000", "101011011100",
    "101011100000", "101011101000", "101011101100", "101011110000",
    "101011110100", "101011111000", "101011111100", "101100000000",
    "101101000000", "101101010000", "101101010100", "101101011000",
    "101101011100", "101101100000", "101101101000", "101101101100",
    "101101110000", "101101110100", "101101111000", "101101111100",
    "1011110100", "1011111000", "1011111100", "1100000000",
    "1101000000", "1101010000", "1101010100", "1101011000",
    "1101011100", "1101100000", "1101101000", "1101101100",
    "1101110000", "1101110100", "1101111000", "1101111100",
    "1110000000", "1110100000", "1110101000", "1110101100",
    "1110110000", "1110110100", "1110111000", "1110111100",
    "1111000000", "1111010000", "1111010100", "1111011000",
    "1111011100", "1111100000", "1111101000", "1111101100",
    "1111110000", "1111110100", "1111111000", "1111111100",
    "10000000000", "10100000000", "10101000000", "10101010000",
    "10101010100", "10101011000", "10101011100", "10101100000",
    "10101101000", "10101101100", "10101110000", "10101110100",
    "10101111000", "10101111100", "10110000000", "10110100000",
    "10110101000", "10110101100", "10110110000", "10110110100",
    "10110111000", "10110111100", "10111000000", "10111010000",
    "10111010100", "10111011000", "10111011100", "10111100000",
    "10111101000", "10111101100", "10111110000", "10111110100",
    "10111111000", "10111111100", "11000000000", "11010000000",
    "11010100000", "11010101000", "11010101100", "11010110000",
    "11010110100", "11010111000", "11010111100", "11011000000",
    "11011010000", "11011010100", "11011011000", "11011011100",
    "11011100000", "11011101000", "11011101100", "11011110000",
    "11011110100", "11011111000", "11011111100", "11100000000",
    "11101000000", "11101010000", "11101010100", "11101011000",
};

static const unsigned int mfsk_dec[256] = {
    0x75C, 0x760, 0x768, 0x76C, 0x770, 0x774, 0x778, 0x77C,
    0xA8, 0x780, 0x7A0, 0x7A8, 0x7AC, 0xAC, 0x7B0, 0x7B4,
    0x7B8, 0x7BC, 0x7C0, 0x7D0, 0x7D4, 0x7D8, 0x7DC, 0x7E0,
    0x7E8, 0x7EC, 0x7F0, 0x7F4, 0x7F8, 0x7FC, 0x800, 0xA00,
    0x04, 0x1C0, 0x1FC, 0x2D8, 0x2A8, 0x2A0, 0x200, 0x1BC,
    0x1F4, 0x1F0, 0x2B4, 0x1E0, 0xA0, 0x1D8, 0x1D4, 0x1E8,
    0xE0, 0xF0, 0x140, 0x154, 0x174, 0x160, 0x16C, 0x1A0,
    0x180, 0x1AC, 0x1EC, 0x1F8, 0x2C0, 0x1DC, 0x2BC, 0x1D0,
    0x280, 0xBC, 0x100, 0xD4, 0xDC, 0xB8, 0xF8, 0x150,
    0x158, 0xC0, 0x1B4, 0x17C, 0xF4, 0xE8, 0xFC, 0xD0,
    0xEC, 0x1B0, 0xD8, 0xB4, 0xB0, 0x15C, 0x1A8, 0x168,
    0x170, 0x178, 0x1B8, 0x2E8, 0x2D0, 0x2EC, 0x2D4, 0x2B0,
    0x2AC, 0x14, 0x60, 0x38, 0x34, 0x08, 0x50, 0x58,
    0x30, 0x18, 0x80, 0x70, 0x2C, 0x40, 0x1C, 0x10,
    0x54, 0x78, 0x20, 0x28, 0x0C, 0x3C, 0x6C, 0x68,
    0x74, 0x5C, 0x7C, 0x2DC, 0x2B8, 0x2E0, 0x2F0, 0xA80,
    0xAA0, 0xAA8, 0xAAC, 0xAB0, 0xAB4, 0xAB8, 0xABC, 0xAC0,
    0xAD0, 0xAD4, 0xAD8, 0xADC, 0xAE0, 0xAE8, 0xAEC, 0xAF0,
    0xAF4, 0xAF8, 0xAFC, 0xB00, 0xB40, 0xB50, 0xB54, 0xB58,
    0xB5C, 0xB60, 0xB68, 0xB6C, 0xB70, 0xB74, 0xB78, 0xB7C,
    0x2F4, 0x2F8, 0x2FC, 0x300, 0x340, 0x350, 0x354, 0x358,
    0x35C, 0x360, 0x368, 0x36C, 0x370, 0x374, 0x378, 0x37C,
    0x380, 0x3A0, 0x3A8, 0x3AC, 0x3B0, 0x3B4, 0x3B8, 0x3BC,
    0x3C0, 0x3D0, 0x3D4, 0x3D8, 0x3DC, 0x3E0, 0x3E8, 0x3EC,
    0x3F0, 0x3F4, 0x3F8, 0x3FC, 0x400, 0x500, 0x540, 0x550,
    0x554, 0x558, 0x55C, 0x560, 0x568, 0x56C, 0x570, 0x574,
    0x578, 0x57C, 0x580, 0x5A0, 0x5A8, 0x5AC, 0x5B0, 0x5B4,
    0x5B8, 0x5BC, 0x5C0, 0x5D0, 0x5D4, 0x5D8, 0x5DC, 0x5E0,
    0x5E8, 0x5EC, 0x5F0, 0x5F4, 0x5F8, 0x5FC, 0x600, 0x680,
    0x6A0, 0x6A8, 0x6AC, 0x6B0, 0x6B4, 0x6B8, 0x6BC, 0x6C0,
    0x6D0, 0x6D4, 0x6D8, 0x6DC, 0x6E0, 0x6E8, 0x6EC, 0x6F0,
    0x6F4, 0x6F8, 0x6FC, 0x700, 0x740, 0x750, 0x754, 0x758,
};

static const char *mfsk_varienc(unsigned char c)
{
    return mfsk_enc[c];
}

static int mfsk_varidec(unsigned int code)
{
    int i;

    for (i = 0; i < 256; i++)
        if (code == mfsk_dec[i])
            return i;
    return -1;
}

struct mfsk_params {
    int rate;
    int symlen;
    int symbits;
    int numtones;
    int basetone;
    int depth;
    int preamble;
};

static const struct mfsk_params mfsk_modes[] = {
    { 8000, 2048, 5, 32, 256, 5, 107 },
    { 8000, 1024, 5, 32, 128, 5, 107 },
    { 11025, 1024, 4, 16, 93, 10, 107 },
    { 8000, 512, 4, 16, 64, 10, 107 },
    { 11025, 512, 4, 16, 46, 10, 107 },
    { 8000, 256, 3, 8, 32, 10, 107 },
    { 8000, 256, 4, 16, 32, 10, 107 },
    { 8000, 128, 4, 16, 16, 10, 180 },
    { 8000, 64, 4, 16, 8, 20, 214 },
    { 8000, 128, 4, 16, 16, 400, 2500 },
    { 8000, 64, 4, 16, 8, 800, 5000 }
};

/* Upstream names these backwards: grayencode folds shifts and
 * graydecode xors one shift. Keep both verbatim. */
static unsigned char mfsk_grayencode(unsigned char data)
{
    unsigned char bits = data;

    bits = (unsigned char)(bits ^ (data >> 1));
    bits = (unsigned char)(bits ^ (data >> 2));
    bits = (unsigned char)(bits ^ (data >> 3));
    bits = (unsigned char)(bits ^ (data >> 4));
    bits = (unsigned char)(bits ^ (data >> 5));
    bits = (unsigned char)(bits ^ (data >> 6));
    bits = (unsigned char)(bits ^ (data >> 7));
    return bits;
}

static unsigned char mfsk_graydecode(unsigned char data)
{
    return (unsigned char)(data ^ (data >> 1));
}

static double mfsk_clamp(double x, double lo, double hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static double mfsk_decayavg(double average, double input, int weight)
{
    if (weight <= 1)
        return input;
    return (input - average) / (double)weight + average;
}

#define MFSK_PI 3.141592653589793
#define MFSK_TWOPI (2.0 * MFSK_PI)
#define MFSK_FIRBUFLEN 4096
#define MFSK_SFFT_K1 0.99999999999

typedef struct {
    double re;
    double im;
} mfsk_cmplx;

static double mfsk_cabs(mfsk_cmplx z)
{
    return sqrt(z.re * z.re + z.im * z.im);
}

static double mfsk_carg(mfsk_cmplx z)
{
    return atan2(z.im, z.re);
}

typedef struct {
    int length;
    int pointer;
    double *itaps;
    double *qtaps;
    double ibuf[MFSK_FIRBUFLEN];
    double qbuf[MFSK_FIRBUFLEN];
} mfsk_fir;

static double mfsk_sinc(double x)
{
    if (fabs(x) < 1e-10)
        return 1.0;
    return sin(MFSK_PI * x) / (MFSK_PI * x);
}

static double mfsk_cosc(double x)
{
    if (fabs(x) < 1e-10)
        return 0.0;
    return (1.0 - cos(MFSK_PI * x)) / (MFSK_PI * x);
}

static double mfsk_hamming(double x)
{
    return 0.54 - 0.46 * cos(2.0 * MFSK_PI * x);
}

static double mfsk_mac(const double *a, const double *b,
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

static void mfsk_bp_fir(double *taps, int len, int hilbert, double f1,
    double f2)
{
    int i;

    for (i = 0; i < len; i++) {
        double t = (double)i - (double)(len - 1) / 2.0;
        double h = (double)i / (double)(len - 1);
        double x;

        if (!hilbert) {
            x = (2.0 * f2 * mfsk_sinc(2.0 * f2 * t) -
                2.0 * f1 * mfsk_sinc(2.0 * f1 * t)) *
                mfsk_hamming(h);
        } else {
            x = (2.0 * f2 * mfsk_cosc(2.0 * f2 * t) -
                2.0 * f1 * mfsk_cosc(2.0 * f1 * t)) *
                mfsk_hamming(h);
            x = -x;
        }
        taps[i] = x;
    }
}

static int mfsk_fir_init(mfsk_fir *f, int len)
{
    int i;

    f->itaps = (double *)malloc((size_t)len * sizeof(*f->itaps));
    f->qtaps = (double *)malloc((size_t)len * sizeof(*f->qtaps));
    if (f->itaps == NULL || f->qtaps == NULL) {
        free(f->itaps);
        free(f->qtaps);
        f->itaps = NULL;
        f->qtaps = NULL;
        return -1;
    }
    for (i = 0; i < MFSK_FIRBUFLEN; i++)
        f->ibuf[i] = f->qbuf[i] = 0.0;
    f->length = len;
    f->pointer = len;
    return 0;
}

static int mfsk_fir_init_hilbert(mfsk_fir *f, int len)
{
    if (mfsk_fir_init(f, len) != 0)
        return -1;
    mfsk_bp_fir(f->itaps, len, 0, 0.05, 0.45);
    mfsk_bp_fir(f->qtaps, len, 1, 0.05, 0.45);
    return 0;
}

static int mfsk_fir_init_bandpass(mfsk_fir *f, int len, double f1,
    double f2)
{
    if (mfsk_fir_init(f, len) != 0)
        return -1;
    mfsk_bp_fir(f->itaps, len, 0, f1, f2);
    mfsk_bp_fir(f->qtaps, len, 0, f1, f2);
    return 0;
}

static void mfsk_fir_free(mfsk_fir *f)
{
    free(f->itaps);
    free(f->qtaps);
    f->itaps = NULL;
    f->qtaps = NULL;
}

static void mfsk_fir_run(mfsk_fir *f, mfsk_cmplx in, mfsk_cmplx *out)
{
    f->ibuf[f->pointer] = in.re;
    f->qbuf[f->pointer] = in.im;
    out->re = mfsk_mac(&f->ibuf[f->pointer - f->length], f->itaps,
        (unsigned int)f->length);
    out->im = mfsk_mac(&f->qbuf[f->pointer - f->length], f->qtaps,
        (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == MFSK_FIRBUFLEN) {
        memmove(f->ibuf, f->ibuf + MFSK_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(*f->ibuf));
        memmove(f->qbuf, f->qbuf + MFSK_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(*f->qbuf));
        f->pointer = f->length;
    }
}

typedef struct {
    double *in;
    double out;
    int len;
    int pint;
    int empty;
} mfsk_movavg;

static int mfsk_movavg_init(mfsk_movavg *a, int len)
{
    a->in = (double *)malloc((size_t)len * sizeof(*a->in));
    if (a->in == NULL)
        return -1;
    a->len = len;
    a->empty = 1;
    a->out = 0.0;
    a->pint = 0;
    return 0;
}

static void mfsk_movavg_free(mfsk_movavg *a)
{
    free(a->in);
    a->in = NULL;
}

static void mfsk_movavg_reset(mfsk_movavg *a)
{
    a->empty = 1;
}

static double mfsk_movavg_run(mfsk_movavg *a, double v)
{
    int i;

    if (a->empty) {
        a->empty = 0;
        a->out = 0.0;
        for (i = 0; i < a->len; i++) {
            a->in[i] = v;
            a->out += v;
        }
        a->pint = 0;
        return v;
    }
    a->out = a->out - a->in[a->pint] + v;
    a->in[a->pint] = v;
    if (++a->pint >= a->len)
        a->pint = 0;
    return a->out / (double)a->len;
}

typedef struct {
    mfsk_cmplx vrot;
    mfsk_cmplx bins;
} mfsk_vrotbin;

typedef struct {
    int len;
    int first;
    int last;
    int ptr;
    mfsk_vrotbin *vb;
    mfsk_cmplx *delay;
    double k2;
} mfsk_sfft;

static int mfsk_sfft_init(mfsk_sfft *s, int len, int first, int last)
{
    double phi = 0.0;
    double tau = 2.0 * MFSK_PI / (double)len;
    int i;

    s->vb = (mfsk_vrotbin *)malloc((size_t)len * sizeof(*s->vb));
    s->delay = (mfsk_cmplx *)malloc((size_t)len * sizeof(*s->delay));
    if (s->vb == NULL || s->delay == NULL) {
        free(s->vb);
        free(s->delay);
        s->vb = NULL;
        s->delay = NULL;
        return -1;
    }
    s->len = len;
    s->first = first;
    s->last = last;
    s->ptr = 0;
    s->k2 = 1.0;
    for (i = 0; i < len; i++) {
        s->vb[i].vrot.re = MFSK_SFFT_K1 * cos(phi);
        s->vb[i].vrot.im = MFSK_SFFT_K1 * sin(phi);
        phi += tau;
        s->delay[i].re = s->delay[i].im = 0.0;
        s->vb[i].bins.re = s->vb[i].bins.im = 0.0;
        s->k2 *= MFSK_SFFT_K1;
    }
    return 0;
}

static void mfsk_sfft_free(mfsk_sfft *s)
{
    free(s->vb);
    free(s->delay);
    s->vb = NULL;
    s->delay = NULL;
}

static void mfsk_sfft_run(mfsk_sfft *s, mfsk_cmplx in,
    mfsk_cmplx *result)
{
    mfsk_cmplx z;
    mfsk_vrotbin *itr, *end;

    z.re = in.re - s->k2 * s->delay[s->ptr].re;
    z.im = in.im - s->k2 * s->delay[s->ptr].im;
    s->delay[s->ptr] = in;
    if (++s->ptr >= s->len)
        s->ptr = 0;
    itr = s->vb + s->first;
    end = s->vb + s->last;
    for (; itr != end; itr++, result++) {
        mfsk_cmplx bv, zv;

        bv.re = itr->bins.re * itr->vrot.re -
            itr->bins.im * itr->vrot.im;
        bv.im = itr->bins.re * itr->vrot.im +
            itr->bins.im * itr->vrot.re;
        zv.re = z.re * itr->vrot.re - z.im * itr->vrot.im;
        zv.im = z.re * itr->vrot.im + z.im * itr->vrot.re;
        itr->bins.re = bv.re + zv.re;
        itr->bins.im = bv.im + zv.im;
        *result = itr->bins;
    }
}

#define MFSK_NASA_K 7
#define MFSK_POLY1 0x6d
#define MFSK_POLY2 0x4f
#define MFSK_PATHMEM 256
#define MFSK_PUNCTURE 128

static unsigned long mfsk_hweight32(unsigned long w)
{
    w = (w & 0x55555555UL) + ((w >> 1) & 0x55555555UL);
    w = (w & 0x33333333UL) + ((w >> 2) & 0x33333333UL);
    w = (w & 0x0F0F0F0FUL) + ((w >> 4) & 0x0F0F0F0FUL);
    w = (w & 0x00FF00FFUL) + ((w >> 8) & 0x00FF00FFUL);
    w = (w & 0x0000FFFFUL) + ((w >> 16) & 0x0000FFFFUL);
    return w;
}

static int mfsk_parity(unsigned long w)
{
    return (int)(mfsk_hweight32(w) & 1UL);
}

typedef struct {
    int traceback;
    int chunksize;
    int nstates;
    int outsize;
    int *output;
    int *metrics;
    int *history;
    int sequence[MFSK_PATHMEM];
    int mettab[2][256];
    unsigned int ptr;
} mfsk_viterbi;

static int mfsk_viterbi_init(mfsk_viterbi *v)
{
    int i;

    v->outsize = 1 << MFSK_NASA_K;
    v->nstates = 1 << (MFSK_NASA_K - 1);
    v->output = (int *)malloc((size_t)v->outsize * sizeof(*v->output));
    v->metrics = (int *)malloc(
        (size_t)MFSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    v->history = (int *)malloc(
        (size_t)MFSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->history));
    if (v->output == NULL || v->metrics == NULL ||
        v->history == NULL) {
        free(v->output);
        free(v->metrics);
        free(v->history);
        v->output = NULL;
        v->metrics = NULL;
        v->history = NULL;
        return -1;
    }
    v->traceback = 45;
    v->chunksize = 1;
    for (i = 0; i < v->outsize; i++) {
        v->output[i] = mfsk_parity((unsigned long)(MFSK_POLY1 & i)) |
            (mfsk_parity((unsigned long)(MFSK_POLY2 & i)) << 1);
    }
    for (i = 0; i < 256; i++) {
        v->mettab[0][i] = 128 - i;
        v->mettab[1][i] = i - 128;
    }
    memset(v->sequence, 0, sizeof(v->sequence));
    memset(v->metrics, 0,
        (size_t)MFSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    memset(v->history, 0,
        (size_t)MFSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->history));
    v->ptr = 0;
    return 0;
}

static void mfsk_viterbi_free(mfsk_viterbi *v)
{
    free(v->output);
    free(v->metrics);
    free(v->history);
    v->output = NULL;
    v->metrics = NULL;
    v->history = NULL;
}

static int mfsk_viterbi_traceback(mfsk_viterbi *v, int *met)
{
    unsigned int p = (v->ptr - 1) % MFSK_PATHMEM;
    int bestmetric = INT_MIN;
    int beststate = 0;
    unsigned int c = 0;
    int i;

    for (i = 0; i < v->nstates; i++) {
        if (v->metrics[p * (unsigned int)v->nstates + i] > bestmetric) {
            bestmetric =
                v->metrics[p * (unsigned int)v->nstates + i];
            beststate = i;
        }
    }
    v->sequence[p] = beststate;
    for (i = 0; i < v->traceback; i++) {
        unsigned int prev = (p - 1) % MFSK_PATHMEM;

        v->sequence[prev] =
            v->history[p * (unsigned int)v->nstates +
            v->sequence[p]];
        p = prev;
    }
    if (met != NULL)
        *met = v->metrics[p * (unsigned int)v->nstates +
            v->sequence[p]];
    for (i = 0; i < v->chunksize; i++) {
        c = (c << 1) | (unsigned int)(v->sequence[p] & 1);
        p = (p + 1) % MFSK_PATHMEM;
    }
    if (met != NULL)
        *met = v->metrics[p * (unsigned int)v->nstates +
            v->sequence[p]] - *met;
    return (int)c;
}

static int mfsk_viterbi_decode(mfsk_viterbi *v,
    const unsigned char *sym, int *met)
{
    unsigned int currptr = v->ptr;
    unsigned int prevptr = (currptr - 1) % MFSK_PATHMEM;
    int met4[4];
    int n;

    met4[0] = v->mettab[0][sym[1]] + v->mettab[0][sym[0]];
    met4[1] = v->mettab[0][sym[1]] + v->mettab[1][sym[0]];
    met4[2] = v->mettab[1][sym[1]] + v->mettab[0][sym[0]];
    met4[3] = v->mettab[1][sym[1]] + v->mettab[1][sym[0]];
    for (n = 0; n < v->nstates; n++) {
        int p0 = n >> 1;
        int p1 = (n + v->nstates) >> 1;
        int m0 = v->metrics[prevptr * (unsigned int)v->nstates + p0] +
            met4[v->output[n]];
        int m1 = v->metrics[prevptr * (unsigned int)v->nstates + p1] +
            met4[v->output[n + v->nstates]];

        if (m0 > m1) {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m0;
            v->history[currptr * (unsigned int)v->nstates + n] = p0;
        } else {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m1;
            v->history[currptr * (unsigned int)v->nstates + n] = p1;
        }
    }
    v->ptr = (v->ptr + 1) % MFSK_PATHMEM;
    if (v->ptr % (unsigned int)v->chunksize == 0)
        return mfsk_viterbi_traceback(v, met);
    if (v->metrics[currptr * (unsigned int)v->nstates] > INT_MAX / 2) {
        int total = MFSK_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] -= INT_MAX / 2;
    }
    if (v->metrics[currptr * (unsigned int)v->nstates] < INT_MIN / 2) {
        int total = MFSK_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] += INT_MIN / 2;
    }
    return -1;
}

typedef struct {
    int *output;
    unsigned int shreg;
    unsigned int shregmask;
} mfsk_encoder;

static int mfsk_encoder_init(mfsk_encoder *e)
{
    int size = 1 << MFSK_NASA_K;
    int i;

    e->output = (int *)malloc((size_t)size * sizeof(*e->output));
    if (e->output == NULL)
        return -1;
    for (i = 0; i < size; i++) {
        e->output[i] = mfsk_parity((unsigned long)(MFSK_POLY1 & i)) |
            (mfsk_parity((unsigned long)(MFSK_POLY2 & i)) << 1);
    }
    e->shreg = 0;
    e->shregmask = (unsigned int)(size - 1);
    return 0;
}

static void mfsk_encoder_free(mfsk_encoder *e)
{
    free(e->output);
    e->output = NULL;
}

static int mfsk_encoder_encode(mfsk_encoder *e, int bit)
{
    e->shreg = (e->shreg << 1) | (bit ? 1U : 0U);
    return e->output[e->shreg & e->shregmask];
}

typedef struct {
    int size;
    int depth;
    int dir;
    int len;
    unsigned char *table;
} mfsk_interleave;

static int mfsk_interleave_init(mfsk_interleave *x, int size,
    int depth, int fwd)
{
    x->size = size;
    x->depth = depth;
    x->dir = fwd;
    x->len = size * size * depth;
    x->table = (unsigned char *)malloc((size_t)x->len);
    if (x->table == NULL)
        return -1;
    memset(x->table, fwd ? 0 : MFSK_PUNCTURE, (size_t)x->len);
    return 0;
}

static void mfsk_interleave_free(mfsk_interleave *x)
{
    free(x->table);
    x->table = NULL;
}

static void mfsk_interleave_symbols(mfsk_interleave *x,
    unsigned char *psyms)
{
    int i, j, k;

    for (k = 0; k < x->depth; k++) {
        for (i = 0; i < x->size; i++) {
            for (j = 0; j < x->size - 1; j++) {
                x->table[x->size * x->size * k + x->size * i + j] =
                    x->table[x->size * x->size * k + x->size * i +
                    j + 1];
            }
        }
        for (i = 0; i < x->size; i++) {
            x->table[x->size * x->size * k + x->size * i +
                x->size - 1] = psyms[i];
        }
        for (i = 0; i < x->size; i++) {
            if (x->dir)
                psyms[i] =
                    x->table[x->size * x->size * k + x->size * i +
                    x->size - i - 1];
            else
                psyms[i] =
                    x->table[x->size * x->size * k + x->size * i + i];
        }
    }
}

static void mfsk_interleave_bits(mfsk_interleave *x, unsigned int *pbits)
{
    unsigned char syms[5];
    int i;

    for (i = 0; i < x->size; i++)
        syms[i] = (unsigned char)((*pbits >>
            (unsigned int)(x->size - i - 1)) & 1U);
    mfsk_interleave_symbols(x, syms);
    *pbits = 0;
    for (i = 0; i < x->size; i++)
        *pbits = (*pbits << 1) | syms[i];
}

#define MFSK_RX_DATA 0
#define MFSK_RX_PICTURE_START 1
#define MFSK_RX_PICTURE 2
#define MFSK_PICHEADER 64
#define MFSK_TRACE_DELAY 352

struct fldi_mfsk {
    fldi_mfsk_mode_t mode;
    int reverse;
    int afc;
    int squelch_open;
    double squelch_value;
    double txlevel_db;
    int samplerate;
    int symlen;
    int symbits;
    int numtones;
    int basetone;
    int depth;
    int preamble;
    double tonespacing;
    double basefreq;
    double bandwidth;
    double center;
    double phaseacc;
    double freqerr;
    mfsk_fir hbfilt;
    mfsk_fir bpfilt;
    mfsk_sfft binsfft;
    mfsk_movavg syncfilter;
    mfsk_viterbi dec1;
    mfsk_viterbi dec2;
    mfsk_encoder enc;
    mfsk_interleave txinlv;
    mfsk_interleave rxinlv;
    mfsk_cmplx *pipe;
    unsigned int pipeptr;
    unsigned int datashreg;
    mfsk_cmplx currvector;
    int currsymbol;
    int prev1symbol;
    int prev2symbol;
    double met1;
    double met2;
    double metric;
    double afcmetric;
    int staticburst;
    int synccounter;
    unsigned char symbolpair[2];
    int symcounter;
    int rx_spp;
    int symbolbit;
    unsigned int bitshreg;
    int bitstate;
    int rxstate;
    int counter;
    int picturesize;
    int pic_w;
    int pic_h;
    int pic_color;
    char picheader[MFSK_PICHEADER];
    int cwi_counter[MFSK_MAX_SYMBOLS];
    int sig_start;
    int sig_stop;
    int code_max_bits;
    int code0_bits;
    double *txscratch;
};

void fldi_mfsk_default_config(fldi_mfsk_config_t *cfg)
{
    cfg->mode = FLDI_MFSK16;
    cfg->center_hz = 1500.0;
    cfg->reverse = 0;
    cfg->afc = 1;
    cfg->squelch_open = 1;
    cfg->squelch_value = 5.0;
    cfg->txlevel_db = -3.0;
}

int fldi_mfsk_native_rate(fldi_mfsk_mode_t mode)
{
    if (mode < FLDI_MFSK4 || mode > FLDI_MFSK128L)
        return -1;
    return mfsk_modes[mode].rate;
}

static int valid_config(const fldi_mfsk_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->mode < FLDI_MFSK4 || cfg->mode > FLDI_MFSK128L)
        return 0;
    if (!isfinite(cfg->center_hz) || cfg->center_hz <= 0.0)
        return 0;
    if (!isfinite(cfg->squelch_value))
        return 0;
    if (!isfinite(cfg->txlevel_db))
        return 0;
    return 1;
}

static void free_internals(fldi_mfsk_t *m)
{
    mfsk_fir_free(&m->hbfilt);
    mfsk_fir_free(&m->bpfilt);
    mfsk_sfft_free(&m->binsfft);
    mfsk_movavg_free(&m->syncfilter);
    mfsk_viterbi_free(&m->dec1);
    mfsk_viterbi_free(&m->dec2);
    mfsk_encoder_free(&m->enc);
    mfsk_interleave_free(&m->txinlv);
    mfsk_interleave_free(&m->rxinlv);
    free(m->pipe);
    free(m->txscratch);
    m->pipe = NULL;
    m->txscratch = NULL;
}

static int build_internals(fldi_mfsk_t *m,
    const fldi_mfsk_config_t *cfg)
{
    const struct mfsk_params *p = &mfsk_modes[cfg->mode];
    double bw, cf, flo, fhi;
    int c;

    memset(m, 0, sizeof(*m));
    m->mode = cfg->mode;
    m->reverse = cfg->reverse ? 1 : 0;
    m->afc = cfg->afc ? 1 : 0;
    m->squelch_open = cfg->squelch_open ? 1 : 0;
    m->squelch_value = cfg->squelch_value;
    m->txlevel_db = cfg->txlevel_db;
    m->samplerate = p->rate;
    m->symlen = p->symlen;
    m->symbits = p->symbits;
    m->numtones = p->numtones;
    m->basetone = p->basetone;
    m->depth = p->depth;
    m->preamble = p->preamble;
    m->tonespacing = (double)m->samplerate / (double)m->symlen;
    m->basefreq = 1.0 * (double)m->samplerate *
        (double)m->basetone / (double)m->symlen;
    m->bandwidth = (double)(m->numtones - 1) * m->tonespacing;
    m->center = cfg->center_hz;
    if (m->center < m->bandwidth / 2.0)
        m->center = m->bandwidth / 2.0;
    if (m->center > 3000.0 - m->bandwidth / 2.0)
        m->center = 3000.0 - m->bandwidth / 2.0;
    if (mfsk_fir_init_hilbert(&m->hbfilt, 37) != 0)
        goto fail;
    bw = (double)(m->numtones - 1) * m->tonespacing;
    cf = m->basefreq + bw / 2.0;
    flo = (cf - bw / 2.0 - 2.0 * m->tonespacing) /
        (double)m->samplerate;
    fhi = (cf + bw / 2.0 + 2.0 * m->tonespacing) /
        (double)m->samplerate;
    if (mfsk_fir_init_bandpass(&m->bpfilt, 127, flo, fhi) != 0)
        goto fail;
    if (mfsk_sfft_init(&m->binsfft, m->symlen, m->basetone,
        m->basetone + m->numtones) != 0)
        goto fail;
    if (mfsk_movavg_init(&m->syncfilter, 8) != 0)
        goto fail;
    m->pipe = (mfsk_cmplx *)calloc(
        (size_t)(2 * m->symlen) * MFSK_MAX_SYMBOLS,
        sizeof(*m->pipe));
    if (m->pipe == NULL)
        goto fail;
    if (mfsk_viterbi_init(&m->dec1) != 0)
        goto fail;
    if (mfsk_viterbi_init(&m->dec2) != 0)
        goto fail;
    if (mfsk_encoder_init(&m->enc) != 0)
        goto fail;
    if (mfsk_interleave_init(&m->txinlv, m->symbits, m->depth,
        1) != 0)
        goto fail;
    if (mfsk_interleave_init(&m->rxinlv, m->symbits, m->depth,
        0) != 0)
        goto fail;
    m->txscratch = (double *)malloc(
        (size_t)m->symlen * sizeof(*m->txscratch));
    if (m->txscratch == NULL)
        goto fail;
    m->datashreg = 1;
    m->code_max_bits = 0;
    for (c = 0; c < 256; c++) {
        int len = (int)strlen(mfsk_varienc((unsigned char)c));

        if (len > m->code_max_bits)
            m->code_max_bits = len;
    }
    m->code0_bits = (int)strlen(mfsk_varienc(0));
    fldi_mfsk_reset_rx(m);
    return 0;
fail:
    free_internals(m);
    return -1;
}

fldi_mfsk_t *fldi_mfsk_alloc(const fldi_mfsk_config_t *cfg)
{
    fldi_mfsk_config_t actual;
    fldi_mfsk_t *m;

    if (cfg == NULL) {
        fldi_mfsk_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_mfsk_t *)malloc(sizeof(*m));
    if (m == NULL)
        return NULL;
    if (build_internals(m, cfg) != 0) {
        free(m);
        return NULL;
    }
    return m;
}

void fldi_mfsk_free(fldi_mfsk_t *m)
{
    if (m == NULL)
        return;
    free_internals(m);
    free(m);
}

int fldi_mfsk_apply_config(fldi_mfsk_t *m,
    const fldi_mfsk_config_t *cfg)
{
    fldi_mfsk_t *fresh;

    if (m == NULL || !valid_config(cfg))
        return -1;
    fresh = (fldi_mfsk_t *)malloc(sizeof(*fresh));
    if (fresh == NULL)
        return -1;
    if (build_internals(fresh, cfg) != 0) {
        free(fresh);
        return -1;
    }
    free_internals(m);
    *m = *fresh;
    free(fresh);
    return 0;
}

static void mfsk_reset_afc(fldi_mfsk_t *m)
{
    m->freqerr = 0.0;
    mfsk_movavg_reset(&m->syncfilter);
}

void fldi_mfsk_reset_rx(fldi_mfsk_t *m)
{
    int i;

    if (m == NULL)
        return;
    m->rxstate = MFSK_RX_DATA;
    m->synccounter = 0;
    m->symcounter = 0;
    m->met1 = 0.0;
    m->met2 = 0.0;
    m->counter = 0;
    m->rx_spp = 8;
    for (i = 0; i < 2 * m->symlen; i++) {
        int j;

        for (j = 0; j < MFSK_MAX_SYMBOLS; j++) {
            m->pipe[(size_t)i * MFSK_MAX_SYMBOLS + (size_t)j].re =
                0.0;
            m->pipe[(size_t)i * MFSK_MAX_SYMBOLS + (size_t)j].im =
                0.0;
        }
    }
    mfsk_reset_afc(m);
    memset(m->picheader, ' ', MFSK_PICHEADER - 1);
    m->picheader[MFSK_PICHEADER - 1] = 0;
    mfsk_movavg_reset(&m->syncfilter);
    m->staticburst = 0;
}

typedef struct {
    char *p;
    int cap;
    int n;
    int trunc;
} mfsk_sink;

static void mfsk_sink_put(mfsk_sink *s, char c)
{
    if (s->n < s->cap)
        s->p[s->n++] = c;
    else
        s->trunc = 1;
}

static mfsk_cmplx mfsk_mixer(fldi_mfsk_t *m, mfsk_cmplx in)
{
    double f = m->center;
    double c;
    double s;
    mfsk_cmplx z;

    f -= m->tonespacing * m->basetone + m->bandwidth / 2.0;
    c = cos(m->phaseacc);
    s = sin(m->phaseacc);
    z.re = in.re * c - in.im * s;
    z.im = in.re * s + in.im * c;
    m->phaseacc -= MFSK_TWOPI * f / (double)m->samplerate;
    if (m->phaseacc < 0.0)
        m->phaseacc += MFSK_TWOPI;
    return z;
}

static int mfsk_harddecode(fldi_mfsk_t *m, const mfsk_cmplx *bins)
{
    double x, max = 0.0, avg = 0.0;
    int i, symbol = 0;
    int burstcount = 0;

    for (i = 0; i < m->numtones; i++)
        avg += mfsk_cabs(bins[i]);
    avg /= (double)m->numtones;
    if (avg < 1e-20)
        avg = 1e-20;
    for (i = 0; i < m->numtones; i++) {
        x = mfsk_cabs(bins[i]);
        if (x > max) {
            max = x;
            symbol = i;
        }
        if (x > 2.0 * avg)
            burstcount++;
    }
    m->staticburst = burstcount == m->numtones ? 1 : 0;
    if (!m->staticburst)
        m->afcmetric = 0.95 * m->afcmetric + 0.05 * (2.0 * max / avg);
    else
        m->afcmetric = 0.0;
    return symbol;
}

static void mfsk_recvbit(fldi_mfsk_t *m, int bit, mfsk_sink *sink);

static void mfsk_decodesymbol(fldi_mfsk_t *m, unsigned char symbol,
    mfsk_sink *sink)
{
    int c, met;

    m->symbolpair[0] = m->symbolpair[1];
    m->symbolpair[1] = symbol;
    m->symcounter = m->symcounter ? 0 : 1;
    if (m->symbits == 5 || m->symbits == 3) {
        if (m->symcounter) {
            if ((c = mfsk_viterbi_decode(&m->dec1, m->symbolpair,
                &met)) == -1)
                return;
            m->met1 = mfsk_decayavg(m->met1, (double)met, 50);
            if (m->met1 < m->met2)
                return;
            m->metric = m->met1;
        } else {
            if ((c = mfsk_viterbi_decode(&m->dec2, m->symbolpair,
                &met)) == -1)
                return;
            m->met2 = mfsk_decayavg(m->met2, (double)met, 50);
            if (m->met2 < m->met1)
                return;
            m->metric = m->met2;
        }
    } else {
        if (m->symcounter)
            return;
        if ((c = mfsk_viterbi_decode(&m->dec2, m->symbolpair,
            &met)) == -1)
            return;
        m->met2 = mfsk_decayavg(m->met2, (double)met, 50);
        m->metric = m->met2;
    }
    m->metric -= 60.0;
    m->metric *= 0.5;
    m->metric = mfsk_clamp(m->metric, 0.0, 100.0);
    if (!m->squelch_open)
        return;
    mfsk_recvbit(m, c, sink);
}

static void mfsk_softdecode(fldi_mfsk_t *m, const mfsk_cmplx *bins,
    mfsk_sink *sink)
{
    double binmag, sum = 0.0, avg = 0.0, b[5];
    unsigned char symbols[5];
    int i, j, k, cwi_symbol;

    for (i = 0; i < m->symbits; i++)
        b[i] = 0.0;
    for (i = 0; i < m->numtones; i++) {
        if (m->cwi_counter[i] < 6)
            sum += mfsk_cabs(bins[i]);
    }
    avg = sum / (double)m->numtones;
    if (sum < 1e-10)
        sum = 1e-10;
    if (m->reverse)
        cwi_symbol = (m->numtones - 1) - m->currsymbol;
    else
        cwi_symbol = m->currsymbol;
    for (i = 1; i < m->numtones; i++) {
        if (m->reverse)
            k = (m->numtones - 1) - i;
        else
            k = i;
        if (k == cwi_symbol)
            m->cwi_counter[k]++;
        else
            m->cwi_counter[k]--;
        if (m->cwi_counter[k] < 0)
            m->cwi_counter[k] = 0;
        if (m->cwi_counter[k] > 6)
            m->cwi_counter[k] = 7;
    }
    for (i = 0; i < m->numtones; i++) {
        j = mfsk_graydecode((unsigned char)i);
        if (m->reverse)
            k = (m->numtones - 1) - i;
        else
            k = i;
        if (m->cwi_counter[k] > 6)
            binmag = avg;
        else if (cwi_symbol == k)
            binmag = 2.0 * mfsk_cabs(bins[k]);
        else
            binmag = mfsk_cabs(bins[k]);
        for (k = 0; k < m->symbits; k++)
            b[k] += (j & (1 << (m->symbits - k - 1))) ? binmag :
                -binmag;
    }
    for (i = 0; i < m->symbits; i++) {
        unsigned char softbits;

        if (m->staticburst)
            softbits = 128;
        else
            softbits = (unsigned char)mfsk_clamp(
                128.0 + (b[i] / sum * 256.0), 0.0, 255.0);
        symbols[i] = softbits;
    }
    mfsk_interleave_symbols(&m->rxinlv, symbols);
    for (i = 0; i < m->symbits; i++) {
        m->symbolbit = i + 1;
        mfsk_decodesymbol(m, symbols[i], sink);
        if (m->counter)
            return;
    }
}

static int mfsk_check_picture_header(fldi_mfsk_t *m, char c)
{
    char *p;

    if (c >= ' ' && c <= 'z') {
        memmove(m->picheader, m->picheader + 1, MFSK_PICHEADER - 1);
        m->picheader[MFSK_PICHEADER - 2] = c;
    }
    m->pic_w = 0;
    m->pic_h = 0;
    m->pic_color = 0;
    p = strstr(m->picheader, "Pic:");
    if (p == NULL)
        return 0;
    p += 4;
    if (*p == 0)
        return 0;
    while (*p != '\0' && *p >= '0' && *p <= '9')
        m->pic_w = m->pic_w * 10 + (*p++ - '0');
    if (*p++ != 'x')
        return 0;
    while (*p != '\0' && *p >= '0' && *p <= '9')
        m->pic_h = m->pic_h * 10 + (*p++ - '0');
    if (*p == 'C') {
        m->pic_color = 1;
        p++;
    }
    if (*p == ';') {
        if (m->pic_w == 0 || m->pic_h == 0 || m->pic_w > 4095 ||
            m->pic_h > 4095)
            return 0;
        m->rx_spp = 8;
        return 1;
    }
    if (*p == 'p')
        p++;
    else
        return 0;
    if (*p == '\0')
        return 0;
    m->rx_spp = 8;
    if (*p == '4')
        m->rx_spp = 4;
    if (*p == '2')
        m->rx_spp = 2;
    p++;
    if (*p == '\0')
        return 0;
    if (*p != ';')
        return 0;
    if (m->pic_w == 0 || m->pic_h == 0 || m->pic_w > 4095 ||
        m->pic_h > 4095)
        return 0;
    return 1;
}

static void mfsk_recvchar(fldi_mfsk_t *m, int c, mfsk_sink *sink)
{
    if (c == -1 || c == 0)
        return;
    mfsk_sink_put(sink, (char)c);
    if (mfsk_check_picture_header(m, (char)c)) {
        m->counter = MFSK_TRACE_DELAY;
        switch (m->mode) {
        case FLDI_MFSK16:
            if (m->symbolbit == m->symbits)
                m->counter += m->symlen;
            break;
        case FLDI_MFSK32:
            if (m->symbolbit == m->symbits)
                m->counter += m->symlen;
            break;
        case FLDI_MFSK64:
            m->counter = 4956;
            if (m->symbolbit % 2 == 0)
                m->counter += m->symlen;
            break;
        case FLDI_MFSK128:
            m->counter = 1824;
            if (m->symbolbit % 2 == 0)
                m->counter += m->symlen;
            break;
        case FLDI_MFSK31:
            m->counter = 5216;
            if (m->symbolbit == m->symbits)
                m->counter += m->symlen;
            break;
        default:
            break;
        }
        m->rxstate = MFSK_RX_PICTURE_START;
        m->picturesize = m->rx_spp * m->pic_w * m->pic_h *
            (m->pic_color ? 3 : 1);
        memset(m->picheader, ' ', MFSK_PICHEADER - 1);
        m->picheader[MFSK_PICHEADER - 1] = 0;
        return;
    }
    m->counter = 0;
}

static void mfsk_recvbit(fldi_mfsk_t *m, int bit, mfsk_sink *sink)
{
    int c;

    m->datashreg = (m->datashreg << 1) | (bit ? 1U : 0U);
    if ((m->datashreg & 7U) == 1U) {
        c = mfsk_varidec(m->datashreg >> 1);
        mfsk_recvchar(m, c, sink);
        m->datashreg = 1;
    }
}

static void mfsk_synchronize(fldi_mfsk_t *m)
{
    int i, j;
    double syn = -1.0;
    double val, max = 0.0;

    if (m->currsymbol == m->prev1symbol)
        return;
    if (m->prev1symbol == m->prev2symbol)
        return;
    j = (int)m->pipeptr;
    for (i = 0; i < 2 * m->symlen; i++) {
        val = mfsk_cabs(
            m->pipe[(size_t)j * MFSK_MAX_SYMBOLS +
            (size_t)m->prev1symbol]);
        if (val > max) {
            max = val;
            syn = (double)i;
        }
        j = (j + 1) % (2 * m->symlen);
    }
    syn = mfsk_movavg_run(&m->syncfilter, syn);
    m->synccounter +=
        (int)floor((syn - (double)m->symlen) /
        (double)m->numtones + 0.5);
}

static void mfsk_afc(fldi_mfsk_t *m)
{
    mfsk_cmplx z;
    mfsk_cmplx prevvector;
    double f, f1;
    double ts = m->tonespacing / 4.0;

    if (m->staticburst || !m->afc)
        return;
    if (m->metric < m->squelch_value)
        return;
    if (m->afcmetric < 3.0)
        return;
    if (m->currsymbol != m->prev1symbol)
        return;
    if (m->pipeptr == 0)
        prevvector = m->pipe[(size_t)(2 * m->symlen - 1) *
            MFSK_MAX_SYMBOLS + (size_t)m->currsymbol];
    else
        prevvector = m->pipe[(size_t)(m->pipeptr - 1) *
            MFSK_MAX_SYMBOLS + (size_t)m->currsymbol];
    z.re = prevvector.re * m->currvector.re +
        prevvector.im * m->currvector.im;
    z.im = prevvector.re * m->currvector.im -
        prevvector.im * m->currvector.re;
    f = mfsk_carg(z) * (double)m->samplerate / MFSK_TWOPI;
    f1 = m->tonespacing * (double)(m->basetone + m->currsymbol);
    if (fabs(f1 - f) < ts) {
        m->freqerr = mfsk_decayavg(m->freqerr, f1 - f, 32);
        m->center = m->center - m->freqerr;
        if (m->center < m->bandwidth / 2.0)
            m->center = m->bandwidth / 2.0;
        if (m->center > 3000.0 - m->bandwidth / 2.0)
            m->center = 3000.0 - m->bandwidth / 2.0;
    }
}

int fldi_mfsk_rx_feed(fldi_mfsk_t *m, const float *samples, int n,
    char *out, int cap)
{
    mfsk_sink sink;
    int i;

    if (m == NULL || n < 0 || cap < 0)
        return -1;
    if (n > 0 && samples == NULL)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    if (n == 0)
        return 0;
    sink.p = out;
    sink.cap = cap;
    sink.n = 0;
    sink.trunc = 0;
    for (i = 0; i < n; i++) {
        mfsk_cmplx z;
        mfsk_cmplx *bins;

        z.re = (double)samples[i];
        z.im = (double)samples[i];
        mfsk_fir_run(&m->hbfilt, z, &z);
        z = mfsk_mixer(m, z);
        mfsk_fir_run(&m->bpfilt, z, &z);
        bins = &m->pipe[(size_t)m->pipeptr * MFSK_MAX_SYMBOLS];
        mfsk_sfft_run(&m->binsfft, z, bins);
        if (m->rxstate == MFSK_RX_PICTURE_START) {
            if (--m->counter == 0) {
                m->counter = m->picturesize;
                m->rxstate = MFSK_RX_PICTURE;
            }
        }
        if (m->rxstate == MFSK_RX_PICTURE) {
            if (--m->counter == 0) {
                m->rxstate = MFSK_RX_DATA;
                fldi_mfsk_reset_rx(m);
            }
            continue;
        }
        if (--m->synccounter <= 0) {
            m->synccounter = m->symlen;
            m->currsymbol = mfsk_harddecode(m, bins);
            m->currvector = bins[m->currsymbol];
            mfsk_softdecode(m, bins, &sink);
            mfsk_synchronize(m);
            mfsk_afc(m);
            m->prev2symbol = m->prev1symbol;
            m->prev1symbol = m->currsymbol;
        }
        m->pipeptr =
            (m->pipeptr + 1) % (unsigned int)(2 * m->symlen);
    }
    return sink.trunc ? -2 : sink.n;
}

int fldi_mfsk_rx_max_chars(const fldi_mfsk_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return 2 * (n / m->symlen + 3);
}

#define MFSK_MPI 3.14159265358979323846
#define MFSK_SIGLIMIT 0.95

typedef struct {
    float *p;
    int cap;
    int n;
    int trunc;
} mfsk_txout;

static void mfsk_tx_emit(fldi_mfsk_t *m, mfsk_txout *t)
{
    double mult = pow(10.0, m->txlevel_db / 20.0);
    int i;

    if (m->sig_start) {
        int num = m->symlen / 2;

        for (i = 0; i < num; i++)
            m->txscratch[i] *= 0.5 *
                (1.0 - cos(MFSK_MPI * (double)i / (double)num));
        m->sig_start = 0;
    }
    if (m->sig_stop) {
        int num = m->symlen / 2;

        for (i = 0; i < num; i++)
            m->txscratch[m->symlen - i - 1] *= 0.5 *
                (1.0 - cos(MFSK_MPI * (double)i / (double)num));
        m->sig_stop = 0;
    }
    if (mult > MFSK_SIGLIMIT)
        mult = MFSK_SIGLIMIT;
    for (i = 0; i < m->symlen; i++) {
        double v = m->txscratch[i] * mult;

        if (v > MFSK_SIGLIMIT)
            v = MFSK_SIGLIMIT;
        if (v < -MFSK_SIGLIMIT)
            v = -MFSK_SIGLIMIT;
        if (t->n < t->cap)
            t->p[t->n++] = (float)v;
        else
            t->trunc = 1;
    }
}

static void mfsk_sendsymbol(fldi_mfsk_t *m, int sym, mfsk_txout *t)
{
    double f = m->center - m->bandwidth / 2.0;
    double phaseincr;
    int i;

    sym = mfsk_grayencode((unsigned char)(sym & (m->numtones - 1)));
    if (m->reverse)
        sym = (m->numtones - 1) - sym;
    phaseincr = MFSK_TWOPI * (f + sym * m->tonespacing) /
        (double)m->samplerate;
    for (i = 0; i < m->symlen; i++) {
        m->txscratch[i] = cos(m->phaseacc);
        m->phaseacc -= phaseincr;
        if (m->phaseacc < 0.0)
            m->phaseacc += MFSK_TWOPI;
    }
    mfsk_tx_emit(m, t);
}

static void mfsk_sendbit(fldi_mfsk_t *m, int bit, mfsk_txout *t)
{
    int data = mfsk_encoder_encode(&m->enc, bit);
    int i;

    for (i = 0; i < 2; i++) {
        m->bitshreg = (m->bitshreg << 1) |
            (unsigned int)((data >> i) & 1);
        m->bitstate++;
        if (m->bitstate == m->symbits) {
            mfsk_interleave_bits(&m->txinlv, &m->bitshreg);
            mfsk_sendsymbol(m, (int)m->bitshreg, t);
            m->bitstate = 0;
            m->bitshreg = 0;
        }
    }
}

static void mfsk_sendchar(fldi_mfsk_t *m, unsigned char c,
    mfsk_txout *t)
{
    const char *code = mfsk_varienc(c);

    while (*code != '\0')
        mfsk_sendbit(m, *code++ - '0', t);
}

static void mfsk_sendidle(fldi_mfsk_t *m, mfsk_txout *t)
{
    int i;

    mfsk_sendchar(m, 0, t);
    mfsk_sendbit(m, 1, t);
    for (i = 0; i < 32; i++)
        mfsk_sendbit(m, 0, t);
}

static void mfsk_flushtx(fldi_mfsk_t *m, int nbits, mfsk_txout *t)
{
    int i;

    mfsk_sendbit(m, 1, t);
    for (i = 0; i < nbits; i++)
        mfsk_sendbit(m, 0, t);
    m->bitstate = 0;
}

static void mfsk_clearbits(fldi_mfsk_t *m)
{
    int data = mfsk_encoder_encode(&m->enc, 0);
    int k, i;

    for (k = 0; k < m->preamble; k++) {
        for (i = 0; i < 2; i++) {
            m->bitshreg = (m->bitshreg << 1) |
                (unsigned int)((data >> i) & 1);
            m->bitstate++;
            if (m->bitstate == m->symbits) {
                mfsk_interleave_bits(&m->txinlv, &m->bitshreg);
                m->bitstate = 0;
                m->bitshreg = 0;
            }
        }
    }
}

static int mfsk_tx_prep(fldi_mfsk_t *m, float *out, int cap,
    mfsk_txout *t)
{
    if (m == NULL || cap < 0)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    t->p = out;
    t->cap = cap;
    t->n = 0;
    t->trunc = 0;
    return 0;
}

int fldi_mfsk_tx_begin(fldi_mfsk_t *m, float *out, int cap)
{
    mfsk_txout t;
    int i;

    if (mfsk_tx_prep(m, out, cap, &t) != 0)
        return -1;
    m->bitstate = 0;
    mfsk_clearbits(m);
    m->sig_start = 1;
    if (m->mode != FLDI_MFSK64L && m->mode != FLDI_MFSK128L) {
        for (i = 0; i < m->preamble / 3; i++)
            mfsk_sendbit(m, 0, &t);
    }
    m->sig_start = 1;
    mfsk_sendchar(m, '\r', &t);
    mfsk_sendchar(m, 2, &t);
    mfsk_sendchar(m, '\r', &t);
    return t.trunc ? -2 : t.n;
}

int fldi_mfsk_tx_putc(fldi_mfsk_t *m, unsigned char c, float *out,
    int cap)
{
    mfsk_txout t;

    if (mfsk_tx_prep(m, out, cap, &t) != 0)
        return -1;
    mfsk_sendchar(m, c, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_mfsk_tx_idle(fldi_mfsk_t *m, float *out, int cap)
{
    mfsk_txout t;

    if (mfsk_tx_prep(m, out, cap, &t) != 0)
        return -1;
    mfsk_sendidle(m, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_mfsk_tx_end(fldi_mfsk_t *m, float *out, int cap)
{
    mfsk_txout t;

    if (mfsk_tx_prep(m, out, cap, &t) != 0)
        return -1;
    mfsk_sendchar(m, '\r', &t);
    mfsk_sendchar(m, 4, &t);
    m->sig_stop = 1;
    mfsk_sendchar(m, '\r', &t);
    mfsk_flushtx(m, m->preamble, &t);
    m->rxstate = MFSK_RX_DATA;
    return t.trunc ? -2 : t.n;
}

static int mfsk_char_syms(const fldi_mfsk_t *m)
{
    return (m->symbits - 1 + 2 * m->code_max_bits) / m->symbits;
}

int fldi_mfsk_tx_putc_span(const fldi_mfsk_t *m)
{
    if (m == NULL)
        return -1;
    return mfsk_char_syms(m) * m->symlen;
}

int fldi_mfsk_tx_begin_span(const fldi_mfsk_t *m)
{
    int syms;

    if (m == NULL)
        return -1;
    syms = 3 * mfsk_char_syms(m);
    if (m->mode != FLDI_MFSK64L && m->mode != FLDI_MFSK128L)
        syms += (m->symbits - 1 + 2 * (m->preamble / 3)) /
            m->symbits;
    return syms * m->symlen;
}

int fldi_mfsk_tx_idle_span(const fldi_mfsk_t *m)
{
    if (m == NULL)
        return -1;
    return ((m->symbits - 1 + 2 * (m->code0_bits + 33)) /
        m->symbits) * m->symlen;
}

int fldi_mfsk_tx_end_span(const fldi_mfsk_t *m)
{
    if (m == NULL)
        return -1;
    return (3 * mfsk_char_syms(m) +
        (m->symbits - 1 + 2 * (1 + m->preamble)) / m->symbits) *
        m->symlen;
}

