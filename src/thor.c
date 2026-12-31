/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, John Douyere, VK2ETA,
 * and John Phelps, KL4YFD, with contributors.
 * Upstream: src/thor/thor.cxx, src/thor/thorvaricode.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx and src/mfsk/interleave.cxx, FLDigi 4.1.23.
 * MFSK varicode by Nino Porcelli, IZ8BLY. Viterbi decoder and
 * interleaver adapted from gmfsk by Tomi Manninen, OH2BNS. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/complex.h>
#include <fldigi/thor.h>

#define THOR_PI 3.141592653589793
#define THOR_TWOPI (2.0 * THOR_PI)
#define THOR_NUMTONES 18
#define THOR_MAXFFTS 8
#define THOR_BASEFREQ 1500.0
#define THOR_FIRSTIF 2000.0
#define THOR_SLOWPATHS 3
#define THOR_FASTPATHS 5
#define THOR_MAXPATHS (8 * THOR_FASTPATHS * THOR_NUMTONES)
#define THOR_FIRBUFLEN 4096
#define THOR_HILBERTLEN 37
#define THOR_SFFT_K1 0.99999999999
#define THOR_NASA_K 7
#define THOR_NASA_POLY1 0x6d
#define THOR_NASA_POLY2 0x4f
#define THOR_K15 15
#define THOR_K15_POLY1 044735
#define THOR_K15_POLY2 063057
#define THOR_PATHMEM 256
#define THOR_PUNCTURE 128
#define THOR_SIGLIMIT 0.95
#define THOR_DEFAULT_SECONDARY "fldigi 4.1.23 "

/* Double-precision complex pair mirroring std::complex<double>. */
typedef struct {
    double re, im;
} thor_cmplx;

static double thor_abs(thor_cmplx z)
{
    return hypot(z.re, z.im);
}

/* FIR filter used as the analytic-signal Hilbert pair. Only
 * the complex run path is used. */
typedef struct {
    int length;
    int pointer;
    double *itaps;
    double *qtaps;
    double ibuf[THOR_FIRBUFLEN];
    double qbuf[THOR_FIRBUFLEN];
} thor_fir;

static double thor_sinc(double x)
{
    if (fabs(x) < 1e-10)
        return 1.0;
    return sin(THOR_PI * x) / (THOR_PI * x);
}

static double thor_cosc(double x)
{
    if (fabs(x) < 1e-10)
        return 0.0;
    return (1.0 - cos(THOR_PI * x)) / (THOR_PI * x);
}

static double thor_hamming(double x)
{
    return 0.54 - 0.46 * cos(2.0 * THOR_PI * x);
}

static double thor_mac(const double *a, const double *b,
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

static void thor_bp_fir(double *taps, int len, int hilbert, double f1,
    double f2)
{
    int i;

    for (i = 0; i < len; i++) {
        double t = (double)i - (double)(len - 1) / 2.0;
        double h = (double)i / (double)(len - 1);
        double x;

        if (!hilbert) {
            x = (2.0 * f2 * thor_sinc(2.0 * f2 * t) -
                2.0 * f1 * thor_sinc(2.0 * f1 * t)) *
                thor_hamming(h);
        } else {
            x = (2.0 * f2 * thor_cosc(2.0 * f2 * t) -
                2.0 * f1 * thor_cosc(2.0 * f1 * t)) *
                thor_hamming(h);
            x = -x;
        }
        taps[i] = x;
    }
}

static int thor_fir_init_hilbert(thor_fir *f, int len)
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
    thor_bp_fir(f->itaps, len, 0, 0.05, 0.45);
    thor_bp_fir(f->qtaps, len, 1, 0.05, 0.45);
    for (i = 0; i < THOR_FIRBUFLEN; i++)
        f->ibuf[i] = f->qbuf[i] = 0.0;
    f->length = len;
    f->pointer = len;
    return 0;
}

static void thor_fir_free(thor_fir *f)
{
    free(f->itaps);
    free(f->qtaps);
    f->itaps = NULL;
    f->qtaps = NULL;
}

static void thor_fir_run(thor_fir *f, thor_cmplx in, thor_cmplx *out)
{
    f->ibuf[f->pointer] = in.re;
    f->qbuf[f->pointer] = in.im;
    out->re = thor_mac(&f->ibuf[f->pointer - f->length], f->itaps,
        (unsigned int)f->length);
    out->im = thor_mac(&f->qbuf[f->pointer - f->length], f->qtaps,
        (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == THOR_FIRBUFLEN) {
        memmove(f->ibuf, f->ibuf + THOR_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(*f->ibuf));
        memmove(f->qbuf, f->qbuf + THOR_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(*f->qbuf));
        f->pointer = f->length;
    }
}

/* Moving-average filter for the sync tracker. */
typedef struct {
    double *in;
    double out;
    int len;
    int pint;
    int empty;
} thor_movavg;

static int thor_movavg_init(thor_movavg *a, int len)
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

static void thor_movavg_free(thor_movavg *a)
{
    free(a->in);
    a->in = NULL;
}

static void thor_movavg_reset(thor_movavg *a)
{
    a->empty = 1;
}

static double thor_movavg_run(thor_movavg *a, double v)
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

/* Sliding DFT over one symbol window. Bins outside the tone
 * range are never computed. */
typedef struct {
    thor_cmplx vrot;
    thor_cmplx bins;
} thor_vrotbin;

typedef struct {
    int len;
    int first;
    int last;
    int ptr;
    thor_vrotbin *vb;
    thor_cmplx *delay;
    double k2;
} thor_sfft;

static int thor_sfft_init(thor_sfft *s, int len, int first, int last)
{
    double phi = 0.0;
    double tau = 2.0 * THOR_PI / (double)len;
    int i;

    s->vb = (thor_vrotbin *)malloc((size_t)len * sizeof(*s->vb));
    s->delay = (thor_cmplx *)malloc((size_t)len * sizeof(*s->delay));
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
        s->vb[i].vrot.re = THOR_SFFT_K1 * cos(phi);
        s->vb[i].vrot.im = THOR_SFFT_K1 * sin(phi);
        phi += tau;
        s->delay[i].re = s->delay[i].im = 0.0;
        s->vb[i].bins.re = s->vb[i].bins.im = 0.0;
        s->k2 *= THOR_SFFT_K1;
    }
    return 0;
}

static void thor_sfft_free(thor_sfft *s)
{
    free(s->vb);
    free(s->delay);
    s->vb = NULL;
    s->delay = NULL;
}

static void thor_sfft_run(thor_sfft *s, thor_cmplx in, thor_cmplx *result,
    int stride)
{
    thor_cmplx z;
    thor_vrotbin *itr, *end;

    z.re = in.re - s->k2 * s->delay[s->ptr].re;
    z.im = in.im - s->k2 * s->delay[s->ptr].im;
    s->delay[s->ptr] = in;
    if (++s->ptr >= s->len)
        s->ptr = 0;
    itr = s->vb + s->first;
    end = s->vb + s->last;
    for (; itr != end; itr++, result += stride) {
        thor_cmplx bv, zv;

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

static unsigned long thor_hweight32(unsigned long w)
{
    w = (w & 0x55555555UL) + ((w >> 1) & 0x55555555UL);
    w = (w & 0x33333333UL) + ((w >> 2) & 0x33333333UL);
    w = (w & 0x0F0F0F0FUL) + ((w >> 4) & 0x0F0F0F0FUL);
    w = (w & 0x00FF00FFUL) + ((w >> 8) & 0x00FF00FFUL);
    w = (w & 0x0000FFFFUL) + ((w >> 16) & 0x0000FFFFUL);
    return w;
}

static int thor_parity(unsigned long w)
{
    return (int)(thor_hweight32(w) & 1UL);
}

/* Soft-decision Viterbi decoder. Metrics and history run
 * flat in traceback-major order. The confidence metric is
 * display-only upstream, so decode drops it. */
typedef struct {
    int traceback;
    int chunksize;
    int nstates;
    int outsize;
    int *output;
    int *metrics;
    int *history;
    int sequence[THOR_PATHMEM];
    int mettab[2][256];
    unsigned int ptr;
} thor_viterbi;

static int thor_viterbi_init(thor_viterbi *v, int k, int poly1,
    int poly2, int traceback)
{
    int i;

    v->outsize = 1 << k;
    v->nstates = 1 << (k - 1);
    v->output = (int *)malloc((size_t)v->outsize * sizeof(*v->output));
    v->metrics = (int *)malloc(
        (size_t)THOR_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    v->history = (int *)malloc(
        (size_t)THOR_PATHMEM * (size_t)v->nstates *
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
    v->traceback = traceback;
    v->chunksize = 1;
    for (i = 0; i < v->outsize; i++) {
        v->output[i] = thor_parity((unsigned long)(poly1 & i)) |
            (thor_parity((unsigned long)(poly2 & i)) << 1);
    }
    for (i = 0; i < 256; i++) {
        v->mettab[0][i] = 128 - i;
        v->mettab[1][i] = i - 128;
    }
    memset(v->sequence, 0, sizeof(v->sequence));
    memset(v->metrics, 0,
        (size_t)THOR_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    memset(v->history, 0,
        (size_t)THOR_PATHMEM * (size_t)v->nstates *
        sizeof(*v->history));
    v->ptr = 0;
    return 0;
}

static void thor_viterbi_free(thor_viterbi *v)
{
    free(v->output);
    free(v->metrics);
    free(v->history);
    v->output = NULL;
    v->metrics = NULL;
    v->history = NULL;
}

static int thor_viterbi_traceback(thor_viterbi *v)
{
    unsigned int p = (v->ptr - 1) % THOR_PATHMEM;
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
        unsigned int prev = (p - 1) % THOR_PATHMEM;

        v->sequence[prev] =
            v->history[p * (unsigned int)v->nstates +
            v->sequence[p]];
        p = prev;
    }
    for (i = 0; i < v->chunksize; i++) {
        c = (c << 1) | (unsigned int)(v->sequence[p] & 1);
        p = (p + 1) % THOR_PATHMEM;
    }
    return (int)c;
}

static int thor_viterbi_decode(thor_viterbi *v,
    const unsigned char *sym)
{
    unsigned int currptr = v->ptr;
    unsigned int prevptr = (currptr - 1) % THOR_PATHMEM;
    int met[4];
    int n;

    met[0] = v->mettab[0][sym[1]] + v->mettab[0][sym[0]];
    met[1] = v->mettab[0][sym[1]] + v->mettab[1][sym[0]];
    met[2] = v->mettab[1][sym[1]] + v->mettab[0][sym[0]];
    met[3] = v->mettab[1][sym[1]] + v->mettab[1][sym[0]];
    for (n = 0; n < v->nstates; n++) {
        int p0 = n >> 1;
        int p1 = (n + v->nstates) >> 1;
        int m0 = v->metrics[prevptr * (unsigned int)v->nstates + p0] +
            met[v->output[n]];
        int m1 = v->metrics[prevptr * (unsigned int)v->nstates + p1] +
            met[v->output[n + v->nstates]];

        if (m0 > m1) {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m0;
            v->history[currptr * (unsigned int)v->nstates + n] = p0;
        } else {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m1;
            v->history[currptr * (unsigned int)v->nstates + n] = p1;
        }
    }
    v->ptr = (v->ptr + 1) % THOR_PATHMEM;
    if (v->ptr % (unsigned int)v->chunksize == 0)
        return thor_viterbi_traceback(v);
    if (v->metrics[currptr * (unsigned int)v->nstates] > INT_MAX / 2) {
        int total = THOR_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] -= INT_MAX / 2;
    }
    if (v->metrics[currptr * (unsigned int)v->nstates] < INT_MIN / 2) {
        int total = THOR_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] += INT_MIN / 2;
    }
    return -1;
}

/* Convolutional encoder. */
typedef struct {
    int *output;
    unsigned int shreg;
    unsigned int shregmask;
} thor_encoder;

static int thor_encoder_init(thor_encoder *e, int k, int poly1,
    int poly2)
{
    int size = 1 << k;
    int i;

    e->output = (int *)malloc((size_t)size * sizeof(*e->output));
    if (e->output == NULL)
        return -1;
    for (i = 0; i < size; i++) {
        e->output[i] = thor_parity((unsigned long)(poly1 & i)) |
            (thor_parity((unsigned long)(poly2 & i)) << 1);
    }
    e->shreg = 0;
    e->shregmask = (unsigned int)(size - 1);
    return 0;
}

static void thor_encoder_free(thor_encoder *e)
{
    free(e->output);
    e->output = NULL;
}

static int thor_encoder_encode(thor_encoder *e, int bit)
{
    e->shreg = (e->shreg << 1) | (bit ? 1U : 0U);
    return e->output[e->shreg & e->shregmask];
}

/* Block interleaver. */
typedef struct {
    int size;
    int depth;
    int dir;
    int len;
    unsigned char *table;
} thor_interleave;

static int thor_interleave_init(thor_interleave *x, int depth, int fwd)
{
    x->size = 4;
    x->depth = depth;
    x->dir = fwd;
    x->len = x->size * x->size * depth;
    x->table = (unsigned char *)malloc((size_t)x->len);
    if (x->table == NULL)
        return -1;
    memset(x->table, fwd ? 0 : THOR_PUNCTURE, (size_t)x->len);
    return 0;
}

static void thor_interleave_free(thor_interleave *x)
{
    free(x->table);
    x->table = NULL;
}

static void thor_interleave_symbols(thor_interleave *x,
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

static void thor_interleave_bits(thor_interleave *x, unsigned int *pbits)
{
    unsigned char syms[4];
    int i;

    for (i = 0; i < x->size; i++)
        syms[i] = (unsigned char)((*pbits >>
            (unsigned int)(x->size - i - 1)) & 1U);
    thor_interleave_symbols(x, syms);
    *pbits = 0;
    for (i = 0; i < x->size; i++)
        *pbits = (*pbits << 1) | syms[i];
}

/* Primary character set: the IZ8BLY MFSK varicode shared
 * with the MFSK modem. */
static const char *thor_mfsk_enc[256] = {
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

static const unsigned int thor_mfsk_dec[256] = {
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

static const char *thor_mfsk_varienc(unsigned char c)
{
    return thor_mfsk_enc[c];
}

static int thor_mfsk_varidec(unsigned int code)
{
    int i;

    for (i = 0; i < 256; i++)
        if (code == thor_mfsk_dec[i])
            return i;
    return -1;
}

/* Secondary character set: extended 12-bit codes. */
static const char *thor_sec_enc[91] = {
    "101110000000", "101110100000", "101110101000", "101110101100",
    "101110110000", "101110110100", "101110111000", "101110111100",
    "101111000000", "101111010000", "101111010100", "101111011000",
    "101111011100", "101111100000", "101111101000", "101111101100",
    "101111110000", "101111110100", "101111111000", "101111111100",
    "110000000000", "110100000000", "110101000000", "110101010100",
    "110101011000", "110101011100", "110101100000", "110101101000",
    "110101101100", "110101110000", "110101110100", "110101111000",
    "110101111100", "110110000000", "110110100000", "110110101000",
    "110110101100", "110110110000", "110110110100", "110110111000",
    "110110111100", "110111000000", "110111010000", "110111010100",
    "110111011000", "110111011100", "110111100000", "110111101000",
    "110111101100", "110111110000", "110111110100", "110111111000",
    "110111111100", "111000000000", "111010000000", "111010100000",
    "111010101100", "111010110000", "111010110100", "111010111000",
    "111010111100", "111011000000", "111011010000", "111011010100",
    "111011011000", "111011011100", "111011100000", "111011101000",
    "111011101100", "111011110000", "111011110100", "111011111000",
    "111011111100", "111100000000", "111101000000", "111101010000",
    "111101010100", "111101011000", "111101011100", "111101100000",
    "111101101000", "111101101100", "111101110000", "111101110100",
    "111101111000", "111101111100", "111110000000", "111110100000",
    "111110101000", "111110101100", "111110110000",
};

static const unsigned int thor_sec_dec[91] = {
    0xB80, 0xBA0, 0xBA8, 0xBAC, 0xBB0, 0xBB4, 0xBB8, 0xBBC,
    0xBC0, 0xBD0, 0xBD4, 0xBD8, 0xBDC, 0xBE0, 0xBE8, 0xBEC,
    0xBF0, 0xBF4, 0xBF8, 0xBFC, 0xC00, 0xD00, 0xD40, 0xD54,
    0xD58, 0xD5C, 0xD60, 0xD68, 0xD6C, 0xD70, 0xD74, 0xD78,
    0xD7C, 0xD80, 0xDA0, 0xDA8, 0xDAC, 0xDB0, 0xDB4, 0xDB8,
    0xDBC, 0xDC0, 0xDD0, 0xDD4, 0xDD8, 0xDDC, 0xDE0, 0xDE8,
    0xDEC, 0xDF0, 0xDF4, 0xDF8, 0xDFC, 0xE00, 0xE80, 0xEA0,
    0xEAC, 0xEB0, 0xEB4, 0xEB8, 0xEBC, 0xEC0, 0xED0, 0xED4,
    0xED8, 0xEDC, 0xEE0, 0xEE8, 0xEEC, 0xEF0, 0xEF4, 0xEF8,
    0xEFC, 0xF00, 0xF40, 0xF50, 0xF54, 0xF58, 0xF5C, 0xF60,
    0xF68, 0xF6C, 0xF70, 0xF74, 0xF78, 0xF7C, 0xF80, 0xFA0,
    0xFA8, 0xFAC, 0xFB0,
};

static const char *thor_varienc(int c, int secondary)
{
    if (secondary == 0)
        return thor_mfsk_varienc((unsigned char)c);
    if (c >= ' ' && c <= 'z')
        return thor_sec_enc[c - ' '];
    return thor_mfsk_varienc(0);
}

static int thor_varidec(unsigned int symbol)
{
    int i;

    if (symbol < 0xB80)
        return thor_mfsk_varidec(symbol);
    for (i = 0; i < 91; i++)
        if (symbol == thor_sec_dec[i])
            return ' ' + i + 0x100;
    return -1;
}

/* Double-precision overlap-add filter matching upstream fftfilt
 * sample for sample in exact arithmetic. THOR's pad tail sits on
 * a static-burst knife-edge that float rounding straddles, so the
 * float shared core cannot hold it; the radix-2 transform below
 * keeps the full double path. */
#define THOR_FILTLEN 1024
#define THOR_FILTHALF 512
#define THOR_FILTNTWID 1023

typedef struct {
    thor_cmplx filter[THOR_FILTLEN];
    thor_cmplx timedata[THOR_FILTLEN];
    thor_cmplx freqdata[THOR_FILTLEN];
    thor_cmplx output[THOR_FILTLEN];
    thor_cmplx ovlbuf[THOR_FILTHALF];
    thor_cmplx ht[THOR_FILTLEN];
    thor_cmplx twiddle[THOR_FILTNTWID];
    int inptr;
    int pass;
} thor_filt;

static void thor_filt_fft(thor_cmplx *a,
    const thor_cmplx *twiddle, int inverse)
{
    int i, j, s, k, m, base;

    j = 0;
    for (i = 1; i < THOR_FILTLEN; i++) {
        int bit = THOR_FILTLEN >> 1;

        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            thor_cmplx t = a[i];

            a[i] = a[j];
            a[j] = t;
        }
    }
    base = 0;
    for (s = 1; s <= 10; s++) {
        m = 1 << s;
        for (k = 0; k < THOR_FILTLEN; k += m) {
            for (j = 0; j < m / 2; j++) {
                thor_cmplx w = twiddle[base + j];
                thor_cmplx u = a[k + j];
                thor_cmplx v = a[k + j + m / 2];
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
        for (i = 0; i < THOR_FILTLEN; i++) {
            a[i].re /= THOR_FILTLEN;
            a[i].im /= THOR_FILTLEN;
        }
    }
}

static double thor_filt_sinc(double fc, int i, int len)
{
    if (i == len / 2)
        return 2.0 * fc;
    return sin(2.0 * THOR_PI * fc * (double)(i - len / 2)) /
        (THOR_PI * (double)(i - len / 2));
}

static double thor_filt_blackman(int i, int len)
{
    return 0.42 - 0.50 *
        cos(2.0 * THOR_PI * (double)i / (double)len) +
        0.08 * cos(4.0 * THOR_PI * (double)i / (double)len);
}

static void thor_filt_design(thor_filt *f, double f1, double f2)
{
    int i, s, j, base, lowpass, highpass;
    double scale;

    for (i = 0; i < THOR_FILTLEN; i++) {
        f->filter[i].re = 0.0;
        f->filter[i].im = 0.0;
        f->timedata[i].re = 0.0;
        f->timedata[i].im = 0.0;
        f->freqdata[i].re = 0.0;
        f->freqdata[i].im = 0.0;
        f->output[i].re = 0.0;
        f->output[i].im = 0.0;
        f->ht[i].re = 0.0;
        f->ht[i].im = 0.0;
    }
    for (i = 0; i < THOR_FILTHALF; i++) {
        f->ovlbuf[i].re = 0.0;
        f->ovlbuf[i].im = 0.0;
    }
    f->inptr = 0;
    lowpass = (f2 != 0.0);
    highpass = (f1 != 0.0);
    for (i = 0; i < THOR_FILTHALF; i++) {
        f->ht[i].re = 0.0;
        f->ht[i].im = 0.0;
        if (lowpass)
            f->ht[i].re += thor_filt_sinc(f2, i, THOR_FILTHALF);
        if (highpass)
            f->ht[i].re -= thor_filt_sinc(f1, i, THOR_FILTHALF);
    }
    if (highpass && f2 < f1)
        f->ht[THOR_FILTHALF / 2].re += 1.0;
    for (i = 0; i < THOR_FILTHALF; i++) {
        double w = thor_filt_blackman(i, THOR_FILTHALF);

        f->ht[i].re *= w;
        f->ht[i].im *= w;
    }
    base = 0;
    for (s = 1; s <= 10; s++) {
        int mlen = 1 << s;

        for (j = 0; j < mlen / 2; j++) {
            double ang = THOR_TWOPI * j / mlen;

            f->twiddle[base + j].re = cos(ang);
            f->twiddle[base + j].im = -sin(ang);
        }
        base += mlen / 2;
    }
    for (i = 0; i < THOR_FILTLEN; i++)
        f->freqdata[i] = f->ht[i];
    thor_filt_fft(f->freqdata, f->twiddle, 0);
    for (i = 0; i < THOR_FILTLEN; i++)
        f->filter[i] = f->freqdata[i];
    scale = 0.0;
    for (i = 0; i < THOR_FILTHALF; i++) {
        double mag = thor_abs(f->filter[i]);

        if (mag > scale)
            scale = mag;
    }
    if (scale != 0.0) {
        for (i = 0; i < THOR_FILTLEN; i++) {
            f->filter[i].re /= scale;
            f->filter[i].im /= scale;
        }
    }
    f->pass = 1;
}

static int thor_filt_run(thor_filt *f, thor_cmplx in,
    const thor_cmplx **out)
{
    int i;

    f->timedata[f->inptr++] = in;
    if (f->inptr < THOR_FILTHALF)
        return 0;
    if (f->pass)
        f->pass--;
    for (i = 0; i < THOR_FILTLEN; i++)
        f->freqdata[i] = f->timedata[i];
    thor_filt_fft(f->freqdata, f->twiddle, 0);
    for (i = 0; i < THOR_FILTLEN; i++) {
        double re = f->freqdata[i].re * f->filter[i].re -
            f->freqdata[i].im * f->filter[i].im;
        double im = f->freqdata[i].re * f->filter[i].im +
            f->freqdata[i].im * f->filter[i].re;

        f->freqdata[i].re = re;
        f->freqdata[i].im = im;
    }
    thor_filt_fft(f->freqdata, f->twiddle, 1);
    for (i = 0; i < THOR_FILTHALF; i++) {
        f->output[i].re =
            f->ovlbuf[i].re + f->freqdata[i].re;
        f->output[i].im =
            f->ovlbuf[i].im + f->freqdata[i].im;
        f->ovlbuf[i] = f->freqdata[i + THOR_FILTHALF];
    }
    f->inptr = 0;
    if (f->pass)
        return 0;
    *out = f->output;
    return THOR_FILTHALF;
}

struct fldi_thor {
    fldi_thor_mode_t mode;
    double center;
    int reverse;
    int slowcpu;
    int filter;
    double filter_bw;
    double cwi;
    int soft_symbols;
    int soft_bits;
    int preamble;
    double txlevel_db;
    char *secondary_text;
    int squelch_on;
    double squelch_level;
    int symlen;
    int doublespaced;
    int samplerate;
    int idepth;
    int flushlength;
    int k15;
    double tonespacing;
    double bandwidth;
    int basetone;
    int lotone;
    int hitone;
    int extones;
    int paths;
    int numbins;
    unsigned int twosym;
    thor_fir hilbert;
    thor_sfft binsfft[THOR_MAXFFTS];
    thor_filt ff;
    thor_movavg syncfilter;
    thor_cmplx *pipe;
    unsigned int pipeptr;
    unsigned int datashreg;
    double phase[THOR_MAXFFTS + 1];
    int currsymbol;
    int prev1symbol;
    int prev2symbol;
    int staticburst;
    double sig;
    double noise;
    double s2n;
    double metric;
    int synccounter;
    int symcounter;
    unsigned char lastcwi[THOR_MAXPATHS];
    unsigned char nextcwi[THOR_MAXPATHS];
    int lastc;
    int lastmag;
    int nowmag;
    int prev1rawdoppler;
    double lastdoppler;
    double nowdoppler;
    int preamblecheck;
    int twocount;
    int neg16seen;
    thor_viterbi dec;
    thor_interleave rxinlv;
    thor_encoder enc;
    thor_interleave txinlv;
    int bitstate;
    unsigned char symbolpair[2];
    int txprevtone;
    unsigned int bitshreg;
    unsigned int cptr;
    double txphase;
    double *txscratch;
    int max_code_bits;
};

static int mode_params(fldi_thor_mode_t mode, int *symlen,
    int *doublespaced, int *rate, int *idepth, int *flushlength,
    int *k15)
{
    switch (mode) {
    case FLDI_THOR_MICRO:
        *symlen = 4000;
        *doublespaced = 1;
        *rate = 8000;
        *idepth = 4;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_4:
        *symlen = 2048;
        *doublespaced = 2;
        *rate = 8000;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_5:
        *symlen = 2048;
        *doublespaced = 2;
        *rate = 11025;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_8:
        *symlen = 1024;
        *doublespaced = 2;
        *rate = 8000;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_11:
        *symlen = 1024;
        *doublespaced = 1;
        *rate = 11025;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_16:
        *symlen = 512;
        *doublespaced = 1;
        *rate = 8000;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_22:
        *symlen = 512;
        *doublespaced = 1;
        *rate = 11025;
        *idepth = 10;
        *flushlength = 4;
        *k15 = 0;
        return 0;
    case FLDI_THOR_25X4:
        *symlen = 320;
        *doublespaced = 4;
        *rate = 8000;
        *idepth = 50;
        *flushlength = 40;
        *k15 = 1;
        return 0;
    case FLDI_THOR_50X1:
        *symlen = 160;
        *doublespaced = 1;
        *rate = 8000;
        *idepth = 50;
        *flushlength = 40;
        *k15 = 1;
        return 0;
    case FLDI_THOR_50X2:
        *symlen = 160;
        *doublespaced = 2;
        *rate = 8000;
        *idepth = 50;
        *flushlength = 40;
        *k15 = 1;
        return 0;
    case FLDI_THOR_100:
        *symlen = 80;
        *doublespaced = 1;
        *rate = 8000;
        *idepth = 50;
        *flushlength = 40;
        *k15 = 1;
        return 0;
    default:
        return -1;
    }
}

void fldi_thor_default_config(fldi_thor_config_t *cfg)
{
    cfg->mode = FLDI_THOR_16;
    cfg->center_hz = 1500.0f;
    cfg->reverse = 0;
    cfg->slowcpu = 1;
    cfg->filter = 1;
    cfg->filter_bw = 2.0;
    cfg->cwi = 0.0;
    cfg->soft_symbols = 1;
    cfg->soft_bits = 1;
    cfg->preamble = 1;
    cfg->txlevel_db = -3.0f;
    cfg->secondary_text = NULL;
    cfg->squelch_on = 0;
    cfg->squelch_level = 5.0;
}

int fldi_thor_native_rate(fldi_thor_mode_t mode)
{
    int symlen, doublespaced, rate, idepth, flushlength, k15;

    if (mode_params(mode, &symlen, &doublespaced, &rate, &idepth,
        &flushlength, &k15) != 0)
        return -1;
    return rate;
}

static int valid_config(const fldi_thor_config_t *cfg)
{
    int symlen, doublespaced, rate, idepth, flushlength, k15;

    if (cfg == NULL)
        return 0;
    if (mode_params(cfg->mode, &symlen, &doublespaced, &rate,
        &idepth, &flushlength, &k15) != 0)
        return 0;
    if (!isfinite((double)cfg->center_hz) || cfg->center_hz <= 0.0f)
        return 0;
    if (!isfinite(cfg->filter_bw) || !isfinite(cfg->cwi))
        return 0;
    if (!isfinite((double)cfg->txlevel_db))
        return 0;
    if (!isfinite(cfg->squelch_level))
        return 0;
    return 1;
}

static void free_internals(fldi_thor_t *m)
{
    int i;

    thor_fir_free(&m->hilbert);
    for (i = 0; i < THOR_MAXFFTS; i++)
        thor_sfft_free(&m->binsfft[i]);
    thor_movavg_free(&m->syncfilter);
    free(m->pipe);
    m->pipe = NULL;
    thor_viterbi_free(&m->dec);
    thor_interleave_free(&m->rxinlv);
    thor_encoder_free(&m->enc);
    thor_interleave_free(&m->txinlv);
    free(m->txscratch);
    m->txscratch = NULL;
}

static char *dup_string(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);

    if (copy != NULL)
        memcpy(copy, s, len);
    return copy;
}

static int build(fldi_thor_t *m, const fldi_thor_config_t *cfg)
{
    const char *sec;
    double f1, f2;
    int i, k, poly1, poly2, traceback;

    m->mode = cfg->mode;
    m->reverse = cfg->reverse ? 1 : 0;
    m->slowcpu = cfg->slowcpu ? 1 : 0;
    m->filter = cfg->filter ? 1 : 0;
    m->filter_bw = cfg->filter_bw;
    m->cwi = cfg->cwi;
    m->soft_symbols = cfg->soft_symbols ? 1 : 0;
    m->soft_bits = cfg->soft_bits ? 1 : 0;
    m->preamble = cfg->preamble ? 1 : 0;
    m->txlevel_db = (double)cfg->txlevel_db;
    m->squelch_on = cfg->squelch_on ? 1 : 0;
    m->squelch_level = cfg->squelch_level;
    mode_params(cfg->mode, &m->symlen, &m->doublespaced,
        &m->samplerate, &m->idepth, &m->flushlength, &m->k15);
    m->tonespacing = 1.0 * (double)m->samplerate *
        (double)m->doublespaced / (double)m->symlen;
    m->bandwidth = (double)THOR_NUMTONES * m->tonespacing;
    m->center = (double)cfg->center_hz;
    if (m->center < m->bandwidth / 2.0)
        m->center = m->bandwidth / 2.0;
    if (m->center > 3000.0 - m->bandwidth / 2.0)
        m->center = 3000.0 - m->bandwidth / 2.0;
    sec = cfg->secondary_text;
    if (sec == NULL || sec[0] == '\0')
        sec = THOR_DEFAULT_SECONDARY;
    free(m->secondary_text);
    m->secondary_text = dup_string(sec);
    if (m->secondary_text == NULL)
        return -1;
    if (thor_fir_init_hilbert(&m->hilbert, THOR_HILBERTLEN) != 0)
        goto fail;
    f1 = (THOR_FIRSTIF - 0.5 * m->filter_bw * m->bandwidth) /
        (double)m->samplerate;
    f2 = (THOR_FIRSTIF + 0.5 * m->filter_bw * m->bandwidth) /
        (double)m->samplerate;
    thor_filt_design(&m->ff, f1, f2);
    m->basetone = (int)floor(THOR_BASEFREQ * (double)m->symlen /
        (double)m->samplerate + 0.5);
    if (m->slowcpu) {
        m->extones = 4;
        m->paths = THOR_SLOWPATHS;
    } else {
        m->extones = THOR_NUMTONES / 2;
        m->paths = THOR_FASTPATHS;
    }
    m->lotone = m->basetone - m->extones * m->doublespaced;
    m->hitone = m->basetone + THOR_NUMTONES * m->doublespaced +
        m->extones * m->doublespaced;
    m->numbins = m->hitone - m->lotone;
    for (i = 0; i < THOR_MAXFFTS; i++) {
        m->binsfft[i].vb = NULL;
        m->binsfft[i].delay = NULL;
    }
    for (i = 0; i < m->paths; i++) {
        if (thor_sfft_init(&m->binsfft[i], m->symlen, m->lotone,
            m->hitone) != 0)
            goto fail;
    }
    if (thor_movavg_init(&m->syncfilter, 8) != 0)
        goto fail;
    m->twosym = (unsigned int)(2 * m->symlen);
    m->pipe = (thor_cmplx *)calloc(
        (size_t)m->twosym * (size_t)THOR_MAXFFTS *
        (size_t)THOR_NUMTONES * 6, sizeof(*m->pipe));
    if (m->pipe == NULL)
        goto fail;
    if (m->k15) {
        k = THOR_K15;
        poly1 = THOR_K15_POLY1;
        poly2 = THOR_K15_POLY2;
        traceback = 15 * 12;
    } else {
        k = THOR_NASA_K;
        poly1 = THOR_NASA_POLY1;
        poly2 = THOR_NASA_POLY2;
        traceback = 45;
    }
    if (thor_viterbi_init(&m->dec, k, poly1, poly2, traceback) != 0)
        goto fail;
    if (thor_interleave_init(&m->rxinlv, m->idepth, 0) != 0)
        goto fail;
    if (thor_encoder_init(&m->enc, k, poly1, poly2) != 0)
        goto fail;
    if (thor_interleave_init(&m->txinlv, m->idepth, 1) != 0)
        goto fail;
    m->txscratch = (double *)malloc(
        (size_t)m->symlen * sizeof(*m->txscratch));
    if (m->txscratch == NULL)
        goto fail;
    m->max_code_bits = 0;
    for (i = 0; i < 256; i++) {
        int len = (int)strlen(thor_mfsk_enc[i]);

        if (len > m->max_code_bits)
            m->max_code_bits = len;
    }
    m->pipeptr = 0;
    m->currsymbol = 0;
    m->prev1symbol = 0;
    m->prev2symbol = 0;
    m->staticburst = 0;
    m->metric = 0.0;
    m->s2n = 0.0;
    m->symcounter = 0;
    memset(m->lastcwi, 0, sizeof(m->lastcwi));
    memset(m->nextcwi, 0, sizeof(m->nextcwi));
    m->lastc = 0;
    m->lastmag = 0;
    m->nowmag = 0;
    m->prev1rawdoppler = 0;
    m->lastdoppler = 0.0;
    m->nowdoppler = 0.0;
    m->preamblecheck = 0;
    m->twocount = 0;
    m->neg16seen = 0;
    m->bitstate = 0;
    m->symbolpair[0] = m->symbolpair[1] = 0;
    m->datashreg = 1;
    m->txprevtone = 0;
    m->bitshreg = 0;
    m->cptr = 0;
    m->txphase = 0.0;
    fldi_thor_reset_rx(m);
    return 0;
fail:
    free_internals(m);
    return -1;
}

fldi_thor_t *fldi_thor_alloc(const fldi_thor_config_t *cfg)
{
    fldi_thor_config_t def;
    fldi_thor_t *m;

    if (cfg == NULL) {
        fldi_thor_default_config(&def);
        cfg = &def;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_thor_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    if (build(m, cfg) != 0) {
        free(m->secondary_text);
        free(m);
        return NULL;
    }
    return m;
}

void fldi_thor_free(fldi_thor_t *m)
{
    if (m == NULL)
        return;
    free_internals(m);
    free(m->secondary_text);
    free(m);
}

int fldi_thor_apply_config(fldi_thor_t *m,
    const fldi_thor_config_t *cfg)
{
    fldi_thor_t *fresh;

    if (m == NULL || !valid_config(cfg))
        return -1;
    fresh = (fldi_thor_t *)calloc(1, sizeof(*fresh));
    if (fresh == NULL)
        return -1;
    if (build(fresh, cfg) != 0) {
        free(fresh->secondary_text);
        free(fresh);
        return -1;
    }
    free_internals(m);
    free(m->secondary_text);
    *m = *fresh;
    free(fresh);
    return 0;
}

void fldi_thor_reset_rx(fldi_thor_t *m)
{
    int i;

    if (m == NULL)
        return;
    m->synccounter = 0;
    m->symcounter = 0;
    for (i = 0; i < THOR_MAXFFTS + 1; i++)
        m->phase[i] = 0.0;
    thor_movavg_reset(&m->syncfilter);
    m->datashreg = 1;
    m->sig = 6.0;
    m->noise = 6.0;
}

typedef struct {
    char *p;
    int cap;
    int n;
    int trunc;
} thor_sink;

static void thor_sink_put(thor_sink *s, char c)
{
    if (s->n < s->cap)
        s->p[s->n++] = c;
    else
        s->trunc = 1;
}

static thor_cmplx thor_mixer(fldi_thor_t *m, int n, thor_cmplx in)
{
    double f;
    double c;
    double s;
    thor_cmplx z;

    if (n == 0)
        f = m->center - THOR_FIRSTIF;
    else
        f = THOR_FIRSTIF - THOR_BASEFREQ - m->bandwidth * 0.5 +
            (double)(m->samplerate / m->symlen) *
            (double)n / (double)m->paths;
    c = cos(m->phase[n]);
    s = sin(m->phase[n]);
    z.re = c * in.re - s * in.im;
    z.im = c * in.im + s * in.re;
    m->phase[n] -= THOR_TWOPI * f / (double)m->samplerate;
    if (m->phase[n] < 0.0)
        m->phase[n] += THOR_TWOPI;
    return z;
}

static void thor_recvchar(int c, thor_sink *pri, thor_sink *sec)
{
    if (c == -1)
        return;
    if (c & 0x100)
        thor_sink_put(sec, (char)(c & 0xFF));
    else
        thor_sink_put(pri, (char)(c & 0xFF));
}

static void thor_decode_pairs(fldi_thor_t *m, unsigned char symbol,
    thor_sink *pri, thor_sink *sec)
{
    int c, ch;

    m->symbolpair[0] = m->symbolpair[1];
    m->symbolpair[1] = symbol;
    m->symcounter = m->symcounter ? 0 : 1;
    if (m->symcounter)
        return;
    c = thor_viterbi_decode(&m->dec, m->symbolpair);
    if (c == -1)
        return;
    if (m->squelch_on && m->metric < m->squelch_level)
        return;
    m->datashreg = (m->datashreg << 1) | (c ? 1U : 0U);
    if ((m->datashreg & 7U) == 1U) {
        ch = thor_varidec(m->datashreg >> 1);
        thor_recvchar(ch, pri, sec);
        m->datashreg = 1;
    }
}

static int thor_preamble_detect(fldi_thor_t *m, int c)
{
    if (m->twocount > 14)
        m->twocount = 0;
    if (-16 == c && m->twocount > 2)
        m->neg16seen = 1;
    else if (2 != c)
        m->neg16seen = 0;
    else if (2 == c)
        m->twocount++;
    if (-16 != c && 2 != c)
        if (m->twocount > 1)
            m->twocount -= 2;
    if (m->twocount > 4 && m->neg16seen) {
        if (++m->preamblecheck > 4)
            return 1;
    } else {
        m->preamblecheck = 0;
    }
    return 0;
}

static void thor_soft_flush_rx(fldi_thor_t *m)
{
    unsigned char puncture[2], flushsymbols[4];
    int i, j;

    puncture[0] = 128;
    puncture[1] = 128;
    for (i = 0; i < 4; i++)
        flushsymbols[i] = 128;
    for (i = 0; i < 90; i++)
        thor_interleave_symbols(&m->rxinlv, flushsymbols);
    for (j = 0; j < 128; j++)
        thor_viterbi_decode(&m->dec, puncture);
}

static void thor_decodesymbol(fldi_thor_t *m, thor_sink *pri,
    thor_sink *sec)
{
    int c;
    double fdiff;
    unsigned char symbols[4];
    int outofrange = 0;
    int i;

    fdiff = (double)(m->currsymbol - m->prev1symbol);
    if (m->reverse)
        fdiff = -fdiff;
    fdiff /= (double)m->paths;
    fdiff /= (double)m->doublespaced;
    if (fabs(fdiff) > 17.0)
        outofrange = 1;
    c = (int)floor(fdiff + 0.5);
    if (m->preamble) {
        if (thor_preamble_detect(m, c)) {
            thor_soft_flush_rx(m);
            return;
        }
    }
    c -= 2;
    if (c < 0)
        c += THOR_NUMTONES;
    if (m->staticburst || outofrange) {
        symbols[3] = symbols[2] = symbols[1] = symbols[0] = 128;
    } else {
        symbols[3] = (c & 1) == 1 ? 255 : 0;
        c /= 2;
        symbols[2] = (c & 1) == 1 ? 255 : 0;
        c /= 2;
        symbols[1] = (c & 1) == 1 ? 255 : 0;
        c /= 2;
        symbols[0] = (c & 1) == 1 ? 255 : 0;
        c /= 2;
    }
    thor_interleave_symbols(&m->rxinlv, symbols);
    for (i = 0; i < 4; i++)
        thor_decode_pairs(m, symbols[i], pri, sec);
}

static void thor_soft_decodesymbol(fldi_thor_t *m, thor_sink *pri,
    thor_sink *sec)
{
    unsigned char one, zero;
    int c, nextmag = 127, rawdoppler = 0;
    unsigned char lastsymbols[4];
    int outofrange = 0;
    double fdiff;
    int i;

    fdiff = (double)(m->currsymbol - m->prev1symbol);
    if (m->reverse)
        fdiff = -fdiff;
    fdiff /= (double)m->paths;
    fdiff /= (double)m->doublespaced;
    c = (int)floor(fdiff + 0.5);
    if (c < -16 || 0 == c || 1 == c || c > 17)
        outofrange = 1;
    if (m->preamble) {
        if (thor_preamble_detect(m, c)) {
            thor_soft_flush_rx(m);
            m->lastmag = 0;
            return;
        }
    }
    c -= 2;
    if (c < 0)
        c += THOR_NUMTONES;
    rawdoppler = (m->currsymbol - m->prev1symbol) %
        (m->paths * m->doublespaced);
    if (0 == rawdoppler) {
        m->nowdoppler = 1.0;
    } else {
        if (-1 * m->prev1rawdoppler == rawdoppler) {
            rawdoppler = 0;
            m->lastdoppler = 1.0;
        }
        if (abs(rawdoppler) <= m->paths * m->doublespaced / 2)
            m->nowdoppler = 1.0 -
                (1.0 / (double)(m->paths * m->doublespaced)) *
                (double)abs(rawdoppler);
        else
            m->nowdoppler = 0.0 +
                (1.0 / (double)(m->paths * m->doublespaced)) *
                (double)abs(rawdoppler);
    }
    m->prev1rawdoppler = rawdoppler;
    if (outofrange) {
        m->lastmag /= 2;
        m->nowmag = 0;
        nextmag /= 2;
    }
    if (0 == m->currsymbol) {
        m->nowmag = 0;
        nextmag = 0;
    }
    if (m->squelch_on && m->metric < m->squelch_level)
        m->nowmag = 0;
    if (m->staticburst) {
        m->nowmag /= 16;
        nextmag /= 16;
    }
    m->lastmag = (int)((double)m->lastmag * m->lastdoppler);
    if (m->lastmag <= 0) {
        one = 128;
        zero = 128;
    } else if (m->lastmag > 127) {
        one = 255;
        zero = 0;
    } else {
        one = (unsigned char)(m->lastmag + 128);
        zero = (unsigned char)(127 - m->lastmag);
    }
    lastsymbols[3] = (m->lastc & 1) == 1 ? one : zero;
    m->lastc /= 2;
    lastsymbols[2] = (m->lastc & 1) == 1 ? one : zero;
    m->lastc /= 2;
    lastsymbols[1] = (m->lastc & 1) == 1 ? one : zero;
    m->lastc /= 2;
    lastsymbols[0] = (m->lastc & 1) == 1 ? one : zero;
    m->lastc /= 2;
    thor_interleave_symbols(&m->rxinlv, lastsymbols);
    for (i = 0; i < 4; i++)
        thor_decode_pairs(m, lastsymbols[i], pri, sec);
    m->lastc = c;
    m->lastmag = m->nowmag;
    m->nowmag = nextmag;
    m->lastdoppler = m->nowdoppler;
}

static int thor_harddecode(fldi_thor_t *m)
{
    double x, max = 0.0;
    int symbol = 0;
    double avg = 0.0;
    unsigned char cwi[THOR_MAXPATHS];
    double cwmag;
    int i, j;
    int numtests = 10;
    int count;
    thor_cmplx *row = m->pipe +
        (size_t)m->pipeptr * (size_t)THOR_MAXFFTS *
        (size_t)THOR_NUMTONES * 6;

    for (i = 0; i < THOR_MAXPATHS; i++)
        cwi[i] = 0;
    for (i = 0; i < m->paths * m->numbins; i++)
        avg += thor_abs(row[i]);
    avg /= (double)(m->paths * m->numbins);
    if (avg < 1e-10)
        avg = 1e-10;
    for (i = 0; i < m->paths * m->numbins; i++) {
        thor_cmplx *slot;

        cwmag = 0.0;
        count = 0;
        for (j = 1; j <= numtests; j++) {
            int p = (int)m->pipeptr - j;

            if (p < 0)
                p += (int)m->twosym;
            slot = m->pipe + (size_t)j * (size_t)THOR_MAXFFTS *
                (size_t)THOR_NUMTONES * 6;
            cwmag = thor_abs(slot[i]) / (double)numtests;
            if (cwmag >= 50.0 * (1.0 - m->cwi) * avg)
                count++;
        }
        cwi[i] = (count == numtests) ? 1 : 0;
    }
    for (i = 0; i < m->paths * m->numbins; i++) {
        if (cwi[i] == 0) {
            x = thor_abs(row[i]);
            if (x > max) {
                max = x;
                symbol = i;
            }
        }
    }
    m->staticburst = (max / avg < 1.2) ? 1 : 0;
    return symbol;
}

static int thor_softdecode(fldi_thor_t *m)
{
    static const int soft_bailout = 6;
    double x, max = 0.0, avg = 0.0;
    int symbol = 0;
    int avgcount = 0;
    int soft_symbol_trycount = 0;
    int lowest_tone = 0;
    int highest_tone = m->paths * m->numbins;
    int i;
    thor_cmplx *row = m->pipe +
        (size_t)m->pipeptr * (size_t)THOR_MAXFFTS *
        (size_t)THOR_NUMTONES * 6;

    for (i = 0; i < THOR_MAXPATHS; i++)
        m->nextcwi[i] = 0;
    if (m->prev2symbol && (m->prev2symbol < THOR_MAXPATHS - 1))
        m->lastcwi[m->prev2symbol - 1] =
            m->lastcwi[m->prev2symbol] =
            m->lastcwi[m->prev2symbol + 1] = 0;
    lowest_tone += 1;
    highest_tone -= 1;
    for (i = lowest_tone; i < highest_tone; i++) {
        if (!m->lastcwi[i]) {
            avg += thor_abs(row[i]);
            avgcount++;
        }
    }
    avg /= (double)avgcount;
    if (avg < 1e-10)
        avg = 1e-10;
    do {
        soft_symbol_trycount++;
        max = 0.0;
        for (i = lowest_tone; i < highest_tone; i++) {
            x = thor_abs(row[i]);
            if (x > max && !m->nextcwi[i - 1] && !m->nextcwi[i] &&
                !m->nextcwi[i + 1]) {
                max = x;
                symbol = i;
            }
        }
        if (symbol && (symbol < THOR_MAXPATHS - 1)) {
            if (abs(m->prev1symbol - symbol) < m->paths) {
                m->nextcwi[symbol - 1] = m->nextcwi[symbol] =
                    m->nextcwi[symbol + 1] = 1;
            } else if (m->lastcwi[symbol - 1] ||
                m->lastcwi[symbol] || m->lastcwi[symbol + 1]) {
                m->nextcwi[symbol - 1] = m->nextcwi[symbol] =
                    m->nextcwi[symbol + 1] = 1;
            }
        }
    } while (m->nextcwi[symbol] &&
        soft_symbol_trycount < soft_bailout);
    for (i = lowest_tone - 1; i < highest_tone + 1; i++)
        m->lastcwi[i] = m->nextcwi[i];
    m->staticburst = (max / avg < 1.2) ? 1 : 0;
    if (soft_symbol_trycount >= soft_bailout)
        return 0;
    return symbol;
}

static double thor_decayavg(double average, double input, int weight)
{
    if (weight <= 1)
        return input;
    return ((input - average) / (double)weight) + average;
}

static void thor_eval_s2n(fldi_thor_t *m)
{
    thor_cmplx *row = m->pipe +
        (size_t)m->pipeptr * (size_t)THOR_MAXFFTS *
        (size_t)THOR_NUMTONES * 6;
    thor_cmplx *nrow = m->pipe +
        (size_t)((m->pipeptr + (unsigned int)m->symlen) %
        m->twosym) * (size_t)THOR_MAXFFTS *
        (size_t)THOR_NUMTONES * 6;
    double s = thor_abs(row[m->currsymbol]);
    double n = (double)(THOR_NUMTONES - 1) *
        thor_abs(nrow[m->currsymbol]);

    m->sig = thor_decayavg(m->sig, s, s - m->sig > 0.0 ? 4 : 20);
    m->noise = thor_decayavg(m->noise, n, 64);
    if (m->noise)
        m->s2n = 20.0 * log10(m->sig / m->noise);
    else
        m->s2n = 0.0;
    m->metric = 6.0 * (m->s2n + 18.4);
    m->metric = m->metric < 0.0 ? 0.0 :
        m->metric > 100.0 ? 100.0 : m->metric;
}

static void thor_synchronize(fldi_thor_t *m)
{
    double syn = -1.0;
    double val, max = 0.0;
    unsigned int i, j;

    if (m->staticburst)
        return;
    if (m->currsymbol == m->prev1symbol)
        return;
    if (m->prev1symbol == m->prev2symbol)
        return;
    j = m->pipeptr;
    for (i = 0; i < m->twosym; i++) {
        thor_cmplx *slot = m->pipe + (size_t)j *
            (size_t)THOR_MAXFFTS * (size_t)THOR_NUMTONES * 6;

        val = thor_abs(slot[m->prev1symbol]);
        if (val > max) {
            max = val;
            syn = (double)i;
        }
        j = (j + 1) % m->twosym;
    }
    syn = thor_movavg_run(&m->syncfilter, syn);
    m->synccounter +=
        (int)floor(1.0 * (syn - (double)m->symlen) /
        (double)THOR_NUMTONES + 0.5);
}

int fldi_thor_rx_max_chars(const fldi_thor_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / m->symlen + 3;
}

int fldi_thor_rx_feed(fldi_thor_t *m, const float *samples,
    int n, char *out, int cap, char *sec, int sec_cap, int *sec_n)
{
    thor_sink pri, ssec;
    int pos;

    if (m == NULL || samples == NULL || n < 0 || out == NULL ||
        cap < 0 || sec_cap < 0)
        return -1;
    if (sec_cap > 0 && (sec == NULL || sec_n == NULL))
        return -1;
    pri.p = out;
    pri.cap = cap;
    pri.n = 0;
    pri.trunc = 0;
    ssec.p = sec;
    ssec.cap = sec_cap;
    ssec.n = 0;
    ssec.trunc = 0;
    for (pos = 0; pos < n; pos++) {
        thor_cmplx zref;
        thor_cmplx zsingle = { 0.0, 0.0 };
        const thor_cmplx *zp;
        int n_out;
        int i, k;

        zref.re = (double)samples[pos];
        zref.im = (double)samples[pos];
        thor_fir_run(&m->hilbert, zref, &zref);
        zref = thor_mixer(m, 0, zref);
        if (m->filter) {
            n_out = thor_filt_run(&m->ff, zref, &zp);
        } else {
            zsingle = zref;
            zp = NULL;
            n_out = 1;
        }
        for (i = 0; i < n_out; i++) {
            thor_cmplx *dest = m->pipe +
                (size_t)m->pipeptr * (size_t)THOR_MAXFFTS *
                (size_t)THOR_NUMTONES * 6;

            for (k = 0; k < m->paths; k++) {
                thor_cmplx z, zk;

                if (m->filter) {
                    z = zp[i];
                } else {
                    z = zsingle;
                }
                zk = thor_mixer(m, k + 1, z);
                thor_sfft_run(&m->binsfft[k], zk, dest + k,
                    m->paths);
            }
            if (--m->synccounter <= 0) {
                m->synccounter = m->symlen;
                if (m->soft_symbols)
                    m->currsymbol = thor_softdecode(m);
                else
                    m->currsymbol = thor_harddecode(m);
                thor_eval_s2n(m);
                if (m->soft_bits)
                    thor_soft_decodesymbol(m, &pri, &ssec);
                else
                    thor_decodesymbol(m, &pri, &ssec);
                thor_synchronize(m);
                m->prev2symbol = m->prev1symbol;
                m->prev1symbol = m->currsymbol;
            }
            m->pipeptr++;
            if (m->pipeptr >= m->twosym)
                m->pipeptr = 0;
        }
    }
    if (sec_cap > 0)
        *sec_n = ssec.n;
    if (pri.trunc || ssec.trunc)
        return -2;
    return pri.n;
}

typedef struct {
    float *p;
    int cap;
    int n;
    int trunc;
} thor_txout;

static void thor_tx_emit(fldi_thor_t *m, thor_txout *t)
{
    double mult = pow(10.0, m->txlevel_db / 20.0);
    int i;

    if (mult > THOR_SIGLIMIT)
        mult = THOR_SIGLIMIT;
    for (i = 0; i < m->symlen; i++) {
        double v = m->txscratch[i] * mult;

        if (v > THOR_SIGLIMIT)
            v = THOR_SIGLIMIT;
        if (v < -THOR_SIGLIMIT)
            v = -THOR_SIGLIMIT;
        if (t->n < t->cap)
            t->p[t->n++] = (float)v;
        else
            t->trunc = 1;
    }
}

static void thor_sendtone(fldi_thor_t *m, int tone, thor_txout *t)
{
    double f = ((double)tone + 0.5) * m->tonespacing + m->center -
        m->bandwidth / 2.0;
    double phaseincr = THOR_TWOPI * f / (double)m->samplerate;
    int i;

    for (i = 0; i < m->symlen; i++) {
        m->txscratch[i] = cos(m->txphase);
        m->txphase -= phaseincr;
        if (m->txphase < 0.0)
            m->txphase += THOR_TWOPI;
    }
    thor_tx_emit(m, t);
}

static void thor_sendsymbol(fldi_thor_t *m, int sym, thor_txout *t)
{
    int tone = (m->txprevtone + 2 + sym) % THOR_NUMTONES;

    m->txprevtone = tone;
    if (m->reverse)
        tone = (THOR_NUMTONES - 1) - tone;
    thor_sendtone(m, tone, t);
}

static void thor_sendchar(fldi_thor_t *m, unsigned char c,
    int secondary, thor_txout *t)
{
    const char *code = thor_varienc(c, secondary);

    while (*code) {
        int data = thor_encoder_encode(&m->enc, *code++ - '0');
        int i;

        for (i = 0; i < 2; i++) {
            m->bitshreg = (m->bitshreg << 1) |
                ((unsigned int)(data >> i) & 1U);
            m->bitstate++;
            if (m->bitstate == 4) {
                thor_interleave_bits(&m->txinlv, &m->bitshreg);
                thor_sendsymbol(m, (int)m->bitshreg, t);
                m->bitstate = 0;
                m->bitshreg = 0;
            }
        }
    }
}

static void thor_sendidle(fldi_thor_t *m, thor_txout *t)
{
    thor_sendchar(m, 0, 0, t);
}

static void thor_sendsecondary(fldi_thor_t *m, thor_txout *t)
{
    size_t len = strlen(m->secondary_text);
    char chr;

    if (m->cptr >= len)
        m->cptr = 0;
    chr = m->secondary_text[m->cptr++];
    thor_sendchar(m, (unsigned char)chr, 1, t);
}

static void thor_clearbits(fldi_thor_t *m)
{
    int data = thor_encoder_encode(&m->enc, 0);
    int k, i;

    for (k = 0; k < 1400; k++) {
        for (i = 0; i < 2; i++) {
            m->bitshreg = (m->bitshreg << 1) |
                ((unsigned int)(data >> i) & 1U);
            m->bitstate++;
            if (m->bitstate == 4) {
                thor_interleave_bits(&m->txinlv, &m->bitshreg);
                m->bitstate = 0;
                m->bitshreg = 0;
            }
        }
    }
}

static void thor_tx_start(fldi_thor_t *m, thor_txout *t)
{
    int j;

    m->txprevtone = 0;
    m->bitstate = 0;
    m->txphase = 0.0;
    m->cptr = 0;
    thor_clearbits(m);
    for (j = 0; j < 16; j++)
        thor_sendsymbol(m, 0, t);
    thor_sendidle(m, t);
    thor_sendchar(m, '\r', 0, t);
    if (m->mode != FLDI_THOR_MICRO) {
        thor_sendchar(m, 2, 0, t);
        thor_sendchar(m, '\r', 0, t);
    }
}

int fldi_thor_tx_begin(fldi_thor_t *m, float *out, int cap)
{
    thor_txout t;

    if (m == NULL || out == NULL || cap < 0)
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    thor_tx_start(m, &t);
    if (t.trunc)
        return -2;
    return t.n;
}

int fldi_thor_tx_putc(fldi_thor_t *m, int c, float *out, int cap)
{
    thor_txout t;

    if (m == NULL || out == NULL || cap < 0 || c < 0 || c > 255)
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    thor_sendchar(m, (unsigned char)c, 0, &t);
    if (t.trunc)
        return -2;
    return t.n;
}

int fldi_thor_tx_idle(fldi_thor_t *m, float *out, int cap)
{
    thor_txout t;

    if (m == NULL || out == NULL || cap < 0)
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    thor_sendsecondary(m, &t);
    if (t.trunc)
        return -2;
    return t.n;
}

int fldi_thor_tx_end(fldi_thor_t *m, float *out, int cap)
{
    thor_txout t;
    int i;

    if (m == NULL || out == NULL || cap < 0)
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    thor_sendchar(m, '\r', 0, &t);
    if (m->mode != FLDI_THOR_MICRO) {
        thor_sendchar(m, 4, 0, &t);
        thor_sendchar(m, '\r', 0, &t);
    }
    for (i = 0; i < m->flushlength; i++)
        thor_sendidle(m, &t);
    m->bitstate = 0;
    if (t.trunc)
        return -2;
    return t.n;
}

static int thor_char_symbols(int bits)
{
    return (3 + 2 * bits) / 4 + 1;
}

int fldi_thor_tx_begin_span(const fldi_thor_t *m)
{
    int chars;

    if (m == NULL)
        return -1;
    chars = m->mode == FLDI_THOR_MICRO ? 2 : 4;
    return (16 + chars * thor_char_symbols(m->max_code_bits)) *
        m->symlen;
}

int fldi_thor_tx_char_span(const fldi_thor_t *m)
{
    if (m == NULL)
        return -1;
    return thor_char_symbols(m->max_code_bits) * m->symlen;
}

int fldi_thor_tx_idle_span(const fldi_thor_t *m)
{
    if (m == NULL)
        return -1;
    return thor_char_symbols(12) * m->symlen;
}

int fldi_thor_tx_end_span(const fldi_thor_t *m)
{
    int chars;

    if (m == NULL)
        return -1;
    chars = m->mode == FLDI_THOR_MICRO ? 1 : 3;
    return (chars * thor_char_symbols(m->max_code_bits) +
        m->flushlength * thor_char_symbols(m->max_code_bits)) *
        m->symlen;
}
