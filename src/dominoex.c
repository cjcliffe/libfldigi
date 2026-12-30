/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/dominoex/dominoex.cxx, src/dominoex/dominovar.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx and src/mfsk/interleave.cxx, FLDigi 4.1.23.
 * DominoEX varicode adapted from gmfsk by Tomi Manninen, OH2BNS. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/complex.h>
#include <fldigi/dominoex.h>
#include <fldigi/fftfilt.h>

#define DOM_PI 3.141592653589793
#define DOM_TWOPI (2.0 * DOM_PI)
#define DOM_NUMTONES 18
#define DOM_BASEFREQ 1000.0
#define DOM_FIRSTIF 1500.0
#define DOM_FIRBUFLEN 4096
#define DOM_HILBERTLEN 37
#define DOM_SFFT_K1 0.99999999999
#define DOM_NASA_K 7
#define DOM_POLY1 0x6d
#define DOM_POLY2 0x4f
#define DOM_PATHMEM 256
#define DOM_PUNCTURE 128
#define DOM_SIGLIMIT 0.95
#define DOM_MAXVARICODELEN 3
#define DOM_DEFAULT_SECONDARY "fldigi "

static int mode_params(fldi_dominoex_mode_t mode, int *symlen,
    int *doublespaced, int *rate)
{
    switch (mode) {
    case FLDI_DOMINOEX_MICRO:
        *symlen = 4000;
        *doublespaced = 1;
        *rate = 8000;
        return 0;
    case FLDI_DOMINOEX_4:
        *symlen = 2048;
        *doublespaced = 2;
        *rate = 8000;
        return 0;
    case FLDI_DOMINOEX_5:
        *symlen = 2048;
        *doublespaced = 2;
        *rate = 11025;
        return 0;
    case FLDI_DOMINOEX_8:
        *symlen = 1024;
        *doublespaced = 2;
        *rate = 8000;
        return 0;
    case FLDI_DOMINOEX_11:
        *symlen = 1024;
        *doublespaced = 1;
        *rate = 11025;
        return 0;
    case FLDI_DOMINOEX_16:
        *symlen = 512;
        *doublespaced = 1;
        *rate = 8000;
        return 0;
    case FLDI_DOMINOEX_22:
        *symlen = 512;
        *doublespaced = 1;
        *rate = 11025;
        return 0;
    case FLDI_DOMINOEX_44:
        *symlen = 256;
        *doublespaced = 2;
        *rate = 11025;
        return 0;
    case FLDI_DOMINOEX_88:
        *symlen = 128;
        *doublespaced = 1;
        *rate = 11025;
        return 0;
    default:
        return -1;
    }
}

/* Double-precision complex pair mirroring std::complex<double>. */
typedef struct {
    double re, im;
} dom_cmplx;

static double dom_abs(dom_cmplx z)
{
    return hypot(z.re, z.im);
}

/* FIR filter with decimation, used as the analytic-signal Hilbert
 * pair. Only the complex run path is used. */
typedef struct {
    int length;
    int pointer;
    double *itaps;
    double *qtaps;
    double ibuf[DOM_FIRBUFLEN];
    double qbuf[DOM_FIRBUFLEN];
} dom_fir;

static double dom_sinc(double x)
{
    if (fabs(x) < 1e-10)
        return 1.0;
    return sin(DOM_PI * x) / (DOM_PI * x);
}

static double dom_cosc(double x)
{
    if (fabs(x) < 1e-10)
        return 0.0;
    return (1.0 - cos(DOM_PI * x)) / (DOM_PI * x);
}

static double dom_hamming(double x)
{
    return 0.54 - 0.46 * cos(2.0 * DOM_PI * x);
}

static double dom_mac(const double *a, const double *b,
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

static void dom_bp_fir(double *taps, int len, int hilbert, double f1,
    double f2)
{
    int i;

    for (i = 0; i < len; i++) {
        double t = (double)i - (double)(len - 1) / 2.0;
        double h = (double)i / (double)(len - 1);
        double x;

        if (!hilbert) {
            x = (2.0 * f2 * dom_sinc(2.0 * f2 * t) -
                2.0 * f1 * dom_sinc(2.0 * f1 * t)) *
                dom_hamming(h);
        } else {
            x = (2.0 * f2 * dom_cosc(2.0 * f2 * t) -
                2.0 * f1 * dom_cosc(2.0 * f1 * t)) *
                dom_hamming(h);
            x = -x;
        }
        taps[i] = x;
    }
}

static int dom_fir_init_hilbert(dom_fir *f, int len)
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
    dom_bp_fir(f->itaps, len, 0, 0.05, 0.45);
    dom_bp_fir(f->qtaps, len, 1, 0.05, 0.45);
    for (i = 0; i < DOM_FIRBUFLEN; i++)
        f->ibuf[i] = f->qbuf[i] = 0.0;
    f->length = len;
    f->pointer = len;
    return 0;
}

static void dom_fir_free(dom_fir *f)
{
    free(f->itaps);
    free(f->qtaps);
    f->itaps = NULL;
    f->qtaps = NULL;
}

static void dom_fir_run(dom_fir *f, dom_cmplx in, dom_cmplx *out)
{
    f->ibuf[f->pointer] = in.re;
    f->qbuf[f->pointer] = in.im;
    out->re = dom_mac(&f->ibuf[f->pointer - f->length], f->itaps,
        (unsigned int)f->length);
    out->im = dom_mac(&f->qbuf[f->pointer - f->length], f->qtaps,
        (unsigned int)f->length);
    f->pointer++;
    if (f->pointer == DOM_FIRBUFLEN) {
        memmove(f->ibuf, f->ibuf + DOM_FIRBUFLEN - f->length,
            (size_t)f->length * sizeof(*f->ibuf));
        memmove(f->qbuf, f->qbuf + DOM_FIRBUFLEN - f->length,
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
} dom_movavg;

static int dom_movavg_init(dom_movavg *a, int len)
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

static void dom_movavg_free(dom_movavg *a)
{
    free(a->in);
    a->in = NULL;
}

static void dom_movavg_reset(dom_movavg *a)
{
    a->empty = 1;
}

static double dom_movavg_run(dom_movavg *a, double v)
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
    dom_cmplx vrot;
    dom_cmplx bins;
} dom_vrotbin;

typedef struct {
    int len;
    int first;
    int last;
    int ptr;
    dom_vrotbin *vb;
    dom_cmplx *delay;
    double k2;
} dom_sfft;

static int dom_sfft_init(dom_sfft *s, int len, int first, int last)
{
    double phi = 0.0;
    double tau = 2.0 * DOM_PI / (double)len;
    int i;

    s->vb = (dom_vrotbin *)malloc((size_t)len * sizeof(*s->vb));
    s->delay = (dom_cmplx *)malloc((size_t)len * sizeof(*s->delay));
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
        s->vb[i].vrot.re = DOM_SFFT_K1 * cos(phi);
        s->vb[i].vrot.im = DOM_SFFT_K1 * sin(phi);
        phi += tau;
        s->delay[i].re = s->delay[i].im = 0.0;
        s->vb[i].bins.re = s->vb[i].bins.im = 0.0;
        s->k2 *= DOM_SFFT_K1;
    }
    return 0;
}

static void dom_sfft_free(dom_sfft *s)
{
    free(s->vb);
    free(s->delay);
    s->vb = NULL;
    s->delay = NULL;
}

static void dom_sfft_run(dom_sfft *s, dom_cmplx in, dom_cmplx *result,
    int stride)
{
    dom_cmplx z;
    dom_vrotbin *itr, *end;

    z.re = in.re - s->k2 * s->delay[s->ptr].re;
    z.im = in.im - s->k2 * s->delay[s->ptr].im;
    s->delay[s->ptr] = in;
    if (++s->ptr >= s->len)
        s->ptr = 0;
    itr = s->vb + s->first;
    end = s->vb + s->last;
    for (; itr != end; itr++, result += stride) {
        dom_cmplx bv, zv;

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

static unsigned long dom_hweight32(unsigned long w)
{
    w = (w & 0x55555555UL) + ((w >> 1) & 0x55555555UL);
    w = (w & 0x33333333UL) + ((w >> 2) & 0x33333333UL);
    w = (w & 0x0F0F0F0FUL) + ((w >> 4) & 0x0F0F0F0FUL);
    w = (w & 0x00FF00FFUL) + ((w >> 8) & 0x00FF00FFUL);
    w = (w & 0x0000FFFFUL) + ((w >> 16) & 0x0000FFFFUL);
    return w;
}

static int dom_parity(unsigned long w)
{
    return (int)(dom_hweight32(w) & 1UL);
}

/* Soft-decision Viterbi decoder for the FEC path. Metrics and
 * history run flat in traceback-major order. */
typedef struct {
    int traceback;
    int chunksize;
    int nstates;
    int outsize;
    int *output;
    int *metrics;
    int *history;
    int sequence[DOM_PATHMEM];
    int mettab[2][256];
    unsigned int ptr;
} dom_viterbi;

static int dom_viterbi_init(dom_viterbi *v)
{
    int i;

    v->outsize = 1 << DOM_NASA_K;
    v->nstates = 1 << (DOM_NASA_K - 1);
    v->output = (int *)malloc((size_t)v->outsize * sizeof(*v->output));
    v->metrics = (int *)malloc(
        (size_t)DOM_PATHMEM * (size_t)v->nstates * sizeof(*v->metrics));
    v->history = (int *)malloc(
        (size_t)DOM_PATHMEM * (size_t)v->nstates * sizeof(*v->history));
    if (v->output == NULL || v->metrics == NULL || v->history == NULL) {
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
        v->output[i] = dom_parity((unsigned long)(DOM_POLY1 & i)) |
            (dom_parity((unsigned long)(DOM_POLY2 & i)) << 1);
    }
    for (i = 0; i < 256; i++) {
        v->mettab[0][i] = 128 - i;
        v->mettab[1][i] = i - 128;
    }
    memset(v->sequence, 0, sizeof(v->sequence));
    memset(v->metrics, 0,
        (size_t)DOM_PATHMEM * (size_t)v->nstates * sizeof(*v->metrics));
    memset(v->history, 0,
        (size_t)DOM_PATHMEM * (size_t)v->nstates * sizeof(*v->history));
    v->ptr = 0;
    return 0;
}

static void dom_viterbi_free(dom_viterbi *v)
{
    free(v->output);
    free(v->metrics);
    free(v->history);
    v->output = NULL;
    v->metrics = NULL;
    v->history = NULL;
}

static int dom_viterbi_traceback(dom_viterbi *v)
{
    unsigned int p = (v->ptr - 1) % DOM_PATHMEM;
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
        unsigned int prev = (p - 1) % DOM_PATHMEM;

        v->sequence[prev] =
            v->history[p * (unsigned int)v->nstates +
            v->sequence[p]];
        p = prev;
    }
    for (i = 0; i < v->chunksize; i++) {
        c = (c << 1) | (unsigned int)(v->sequence[p] & 1);
        p = (p + 1) % DOM_PATHMEM;
    }
    return (int)c;
}

static int dom_viterbi_decode(dom_viterbi *v, const unsigned char *sym)
{
    unsigned int currptr = v->ptr;
    unsigned int prevptr = (currptr - 1) % DOM_PATHMEM;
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
    v->ptr = (v->ptr + 1) % DOM_PATHMEM;
    if (v->ptr % (unsigned int)v->chunksize == 0)
        return dom_viterbi_traceback(v);
    if (v->metrics[currptr * (unsigned int)v->nstates] > INT_MAX / 2) {
        int total = DOM_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] -= INT_MAX / 2;
    }
    if (v->metrics[currptr * (unsigned int)v->nstates] < INT_MIN / 2) {
        int total = DOM_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] += INT_MIN / 2;
    }
    return -1;
}

/* Convolutional encoder for the FEC path. */
typedef struct {
    int *output;
    unsigned int shreg;
    unsigned int shregmask;
} dom_encoder;

static int dom_encoder_init(dom_encoder *e)
{
    int size = 1 << DOM_NASA_K;
    int i;

    e->output = (int *)malloc((size_t)size * sizeof(*e->output));
    if (e->output == NULL)
        return -1;
    for (i = 0; i < size; i++) {
        e->output[i] = dom_parity((unsigned long)(DOM_POLY1 & i)) |
            (dom_parity((unsigned long)(DOM_POLY2 & i)) << 1);
    }
    e->shreg = 0;
    e->shregmask = (unsigned int)(size - 1);
    return 0;
}

static void dom_encoder_free(dom_encoder *e)
{
    free(e->output);
    e->output = NULL;
}

static int dom_encoder_encode(dom_encoder *e, int bit)
{
    e->shreg = (e->shreg << 1) | (bit ? 1U : 0U);
    return e->output[e->shreg & e->shregmask];
}

/* Block interleaver for the FEC path. */
typedef struct {
    int size;
    int depth;
    int dir;
    int len;
    unsigned char *table;
} dom_interleave;

static int dom_interleave_init(dom_interleave *x, int fwd)
{
    x->size = 4;
    x->depth = 4;
    x->dir = fwd;
    x->len = 64;
    x->table = (unsigned char *)malloc((size_t)x->len);
    if (x->table == NULL)
        return -1;
    memset(x->table, fwd ? 0 : DOM_PUNCTURE, (size_t)x->len);
    return 0;
}

static void dom_interleave_free(dom_interleave *x)
{
    free(x->table);
    x->table = NULL;
}

static void dom_interleave_symbols(dom_interleave *x,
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

static void dom_interleave_bits(dom_interleave *x, unsigned int *pbits)
{
    unsigned char syms[4];
    int i;

    for (i = 0; i < x->size; i++)
        syms[i] = (unsigned char)((*pbits >>
            (unsigned int)(x->size - i - 1)) & 1U);
    dom_interleave_symbols(x, syms);
    *pbits = 0;
    for (i = 0; i < x->size; i++)
        *pbits = (*pbits << 1) | syms[i];
}

#include "dominoex_tables.inc"

#define DOM_SEC2PRI_N \
    ((int)(sizeof(dom_sec2pri) / sizeof(dom_sec2pri[0])))

static const unsigned char *dom_varienc(unsigned char c, int secondary)
{
    return dom_varicode[c + (secondary ? 256 : 0)];
}

static int dom_varidec(unsigned int symbol)
{
    return dom_varidecode[symbol & 0xFFF];
}

static const char *dom_mfsk_varienc(int c)
{
    if (c >= 0 && c < 256)
        return dom_mfsk_varicode[c];
    return dom_mfsk_varicode[0];
}

static int dom_mfsk_varidec(unsigned int symbol)
{
    int i;

    for (i = 0; i < 256; i++) {
        if (symbol == dom_mfsk_varidecode[i])
            return i;
    }
    return -1;
}

static int dom_sec2pri_lookup(int c)
{
    int i;

    for (i = 0; i < DOM_SEC2PRI_N; i++) {
        if ((int)dom_sec2pri[i][0] == c)
            return (int)dom_sec2pri[i][1];
    }
    return c;
}

static unsigned char dom_mu_sec2pri(int c)
{
    if (c >= 'a' && c <= 'z')
        c -= 32;
    c = dom_sec2pri_lookup(c);
    if (c >= 'A' && c <= 'Z')
        c = c - 'A' + 127;
    else if (c >= '0' && c <= '9')
        c = c - '0' + 14;
    else if (c >= ' ' && c <= '"')
        c = c - ' ' + 1;
    else if (c == '_')
        c = 4;
    else if (c >= '$' && c <= '&')
        c = c - '$' + 5;
    else if (c >= '\'' && c <= '*')
        c = c - '\'' + 9;
    else if (c >= '+' && c <= '/')
        c = c - '+' + 24;
    else if (c >= ':' && c <= '<')
        c = c - ':' + 29;
    else if (c >= '=' && c <= '@')
        c = c - '=' + 153;
    else if (c >= '[' && c <= ']')
        c = c - '[' + 157;
    else
        c = '_';
    return (unsigned char)c;
}

static unsigned int dom_mu_prisecchar(unsigned int c)
{
    if (c >= 127 && c < 153)
        c += (unsigned int)('A' - 127) + 0x100;
    else if (c >= 14 && c < 24)
        c += (unsigned int)('0' - 14) + 0x100;
    else if (c >= 1 && c < 4)
        c += (unsigned int)(' ' - 1) + 0x100;
    else if (c == 4)
        c = (unsigned int)'_' + 0x100;
    else if (c >= 5 && c < 8)
        c += (unsigned int)('$' - 5) + 0x100;
    else if (c >= 9 && c < 13)
        c += (unsigned int)('\'' - 9) + 0x100;
    else if (c >= 24 && c < 29)
        c += (unsigned int)('+' - 24) + 0x100;
    else if (c >= 29 && c < 32)
        c += (unsigned int)(':' - 29) + 0x100;
    else if (c >= 153 && c < 157)
        c += (unsigned int)('=' - 153) + 0x100;
    else if (c >= 157 && c < 160)
        c += (unsigned int)('[' - 157) + 0x100;
    return c;
}

struct fldi_dominoex {
    fldi_dominoex_mode_t mode;
    double center;
    int reverse;
    int fec;
    int filter;
    int slowcpu;
    int squelch_open;
    double filter_bw;
    double cwi;
    double txlevel_db;
    char *secondary_text;
    int symlen;
    int doublespaced;
    int samplerate;
    double tonespacing;
    double bandwidth;
    int basetone;
    int lotone;
    int hitone;
    int extones;
    int paths;
    int numbins;
    dom_fir hilbert;
    dom_sfft binsfft[5];
    fldi_fftfilt_t *fft;
    dom_movavg syncfilter;
    dom_cmplx *pipe;
    unsigned int pipeptr;
    unsigned char *cwi_flags;
    double phase[9];
    int currsymbol;
    int prev1symbol;
    int prev2symbol;
    int synccounter;
    unsigned char symbolbuf[DOM_MAXVARICODELEN];
    int symcounter;
    int staticburst;
    int outofrange;
    double txphase;
    int txprevtone;
    unsigned int bitshreg;
    unsigned int sec_ptr;
    double *txscratch;
    dom_viterbi vit;
    dom_encoder enc;
    dom_interleave txinlv;
    dom_interleave rxinlv;
    int mu_bitstate;
    unsigned char mu_symbolpair[2];
    unsigned int mu_datashreg;
    int mu_symcounter;
    int fec_maxpri_bits;
    int fec_maxsec_bits;
};

void fldi_dominoex_default_config(fldi_dominoex_config_t *cfg)
{
    cfg->mode = FLDI_DOMINOEX_11;
    cfg->center_hz = 1500.0f;
    cfg->reverse = 0;
    cfg->fec = 0;
    cfg->filter = 1;
    cfg->filter_bw = 2.0;
    cfg->cwi = 0.0;
    cfg->slowcpu = 0;
    cfg->txlevel_db = -3.0f;
    cfg->secondary_text = NULL;
    cfg->squelch_open = 1;
}

int fldi_dominoex_native_rate(fldi_dominoex_mode_t mode)
{
    int symlen, doublespaced, rate;

    if (mode_params(mode, &symlen, &doublespaced, &rate) != 0)
        return -1;
    return rate;
}

static int valid_config(const fldi_dominoex_config_t *cfg)
{
    int symlen, doublespaced, rate;

    if (cfg == NULL)
        return 0;
    if (mode_params(cfg->mode, &symlen, &doublespaced, &rate) != 0)
        return 0;
    if (!isfinite((double)cfg->center_hz) || cfg->center_hz <= 0.0f)
        return 0;
    if (!isfinite(cfg->filter_bw) || !isfinite(cfg->cwi))
        return 0;
    if (!isfinite((double)cfg->txlevel_db))
        return 0;
    return 1;
}

/* Longest MFSK code reachable through the primary substitution
 * and through the secondary mapping. */
static void fec_measure(fldi_dominoex_t *m)
{
    int c;

    m->fec_maxpri_bits = 0;
    m->fec_maxsec_bits = 0;
    for (c = 0; c < 256; c++) {
        int mapped = c;
        size_t len;

        if (c != '\n') {
            if ((c >= 1 && c <= 7) || (c >= 9 && c <= 12) ||
                (c >= 14 && c <= 31) || (c >= 127 && c <= 159))
                mapped = '_';
            len = strlen(dom_mfsk_varienc(mapped));
            if ((int)len > m->fec_maxpri_bits)
                m->fec_maxpri_bits = (int)len;
        }
        mapped = dom_mu_sec2pri(c);
        len = strlen(dom_mfsk_varienc(mapped));
        if ((int)len > m->fec_maxsec_bits)
            m->fec_maxsec_bits = (int)len;
    }
}

static void free_internals(fldi_dominoex_t *m)
{
    int i;

    dom_fir_free(&m->hilbert);
    for (i = 0; i < m->paths; i++)
        dom_sfft_free(&m->binsfft[i]);
    fldi_fftfilt_free(m->fft);
    dom_movavg_free(&m->syncfilter);
    free(m->pipe);
    free(m->cwi_flags);
    free(m->txscratch);
    dom_viterbi_free(&m->vit);
    dom_encoder_free(&m->enc);
    dom_interleave_free(&m->txinlv);
    dom_interleave_free(&m->rxinlv);
    free(m->secondary_text);
    m->fft = NULL;
    m->pipe = NULL;
    m->cwi_flags = NULL;
    m->txscratch = NULL;
    m->secondary_text = NULL;
}

static int build_internals(fldi_dominoex_t *m,
    const fldi_dominoex_config_t *cfg)
{
    const char *sec;
    size_t seclen;
    double f1, f2;
    int i;

    memset(m, 0, sizeof(*m));
    m->mode = cfg->mode;
    m->reverse = cfg->reverse ? 1 : 0;
    m->fec = cfg->fec ? 1 : 0;
    m->filter = cfg->filter ? 1 : 0;
    m->slowcpu = cfg->slowcpu ? 1 : 0;
    m->squelch_open = cfg->squelch_open ? 1 : 0;
    m->filter_bw = cfg->filter_bw;
    m->cwi = cfg->cwi;
    m->txlevel_db = (double)cfg->txlevel_db;
    mode_params(cfg->mode, &m->symlen, &m->doublespaced, &m->samplerate);
    m->tonespacing = 1.0 * (double)m->samplerate *
        (double)m->doublespaced / (double)m->symlen;
    m->bandwidth = (double)DOM_NUMTONES * m->tonespacing;
    m->center = (double)cfg->center_hz;
    if (m->center < m->bandwidth / 2.0)
        m->center = m->bandwidth / 2.0;
    if (m->center > 3000.0 - m->bandwidth / 2.0)
        m->center = 3000.0 - m->bandwidth / 2.0;
    sec = cfg->secondary_text != NULL &&
        cfg->secondary_text[0] != '\0' ?
        cfg->secondary_text : DOM_DEFAULT_SECONDARY;
    seclen = strlen(sec);
    m->secondary_text = (char *)malloc(seclen + 1);
    if (m->secondary_text == NULL)
        return -1;
    memcpy(m->secondary_text, sec, seclen + 1);
    m->basetone = (int)floor(DOM_BASEFREQ * (double)m->symlen /
        (double)m->samplerate + 0.5);
    if (m->slowcpu) {
        m->extones = 4;
        m->paths = 3;
    } else {
        m->extones = DOM_NUMTONES / 2;
        m->paths = 5;
    }
    m->lotone = m->basetone - m->extones * m->doublespaced;
    m->hitone = m->basetone + DOM_NUMTONES * m->doublespaced +
        m->extones * m->doublespaced;
    m->numbins = m->hitone - m->lotone;
    if (dom_fir_init_hilbert(&m->hilbert, DOM_HILBERTLEN) != 0)
        goto fail;
    m->fft = fldi_fftfilt_alloc(1024);
    if (m->fft == NULL)
        goto fail;
    f1 = (DOM_FIRSTIF - 0.5 * m->filter_bw * m->bandwidth) /
        (double)m->samplerate;
    f2 = (DOM_FIRSTIF + 0.5 * m->filter_bw * m->bandwidth) /
        (double)m->samplerate;
    fldi_fftfilt_create_filter(m->fft, (float)f1, (float)f2);
    for (i = 0; i < m->paths; i++) {
        if (dom_sfft_init(&m->binsfft[i], m->symlen, m->lotone,
            m->hitone) != 0)
            goto fail;
    }
    if (dom_movavg_init(&m->syncfilter, 16) != 0)
        goto fail;
    m->pipe = (dom_cmplx *)calloc(
        (size_t)(2 * m->symlen) *
        (size_t)(m->paths * m->numbins),
        sizeof(*m->pipe));
    if (m->pipe == NULL)
        goto fail;
    m->cwi_flags = (unsigned char *)malloc(
        (size_t)(m->paths * m->numbins));
    if (m->cwi_flags == NULL)
        goto fail;
    m->txscratch = (double *)malloc(
        (size_t)m->symlen * sizeof(*m->txscratch));
    if (m->txscratch == NULL)
        goto fail;
    if (dom_viterbi_init(&m->vit) != 0)
        goto fail;
    if (dom_encoder_init(&m->enc) != 0)
        goto fail;
    if (dom_interleave_init(&m->txinlv, 1) != 0)
        goto fail;
    if (dom_interleave_init(&m->rxinlv, 0) != 0)
        goto fail;
    m->pipeptr = 0;
    m->prev1symbol = 0;
    m->prev2symbol = 0;
    m->mu_datashreg = 1;
    fec_measure(m);
    fldi_dominoex_reset_rx(m);
    return 0;
fail:
    free_internals(m);
    return -1;
}

fldi_dominoex_t *fldi_dominoex_alloc(const fldi_dominoex_config_t *cfg)
{
    fldi_dominoex_config_t actual;
    fldi_dominoex_t *m;

    if (cfg == NULL) {
        fldi_dominoex_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_dominoex_t *)malloc(sizeof(*m));
    if (m == NULL)
        return NULL;
    if (build_internals(m, cfg) != 0) {
        free(m);
        return NULL;
    }
    return m;
}

void fldi_dominoex_free(fldi_dominoex_t *m)
{
    if (m == NULL)
        return;
    free_internals(m);
    free(m);
}

int fldi_dominoex_apply_config(fldi_dominoex_t *m,
    const fldi_dominoex_config_t *cfg)
{
    fldi_dominoex_t *fresh;

    if (m == NULL || !valid_config(cfg))
        return -1;
    fresh = (fldi_dominoex_t *)malloc(sizeof(*fresh));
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

void fldi_dominoex_reset_rx(fldi_dominoex_t *m)
{
    int i;

    if (m == NULL)
        return;
    m->synccounter = 0;
    m->symcounter = 0;
    m->mu_symcounter = 0;
    for (i = 0; i < 9; i++)
        m->phase[i] = 0.0;
    dom_movavg_reset(&m->syncfilter);
    m->mu_datashreg = 1;
    m->staticburst = 0;
}

typedef struct {
    char *p;
    int cap;
    int n;
    int trunc;
} dom_sink;

static void dom_sink_put(dom_sink *s, char c)
{
    if (s->n < s->cap)
        s->p[s->n++] = c;
    else
        s->trunc = 1;
}

static dom_cmplx dom_mixer(fldi_dominoex_t *m, int n, dom_cmplx in)
{
    double f;
    double c;
    double s;
    dom_cmplx z;

    if (n == 0)
        f = m->center - DOM_FIRSTIF;
    else
        f = DOM_FIRSTIF - DOM_BASEFREQ - m->bandwidth / 2.0 +
            m->tonespacing * (double)(n - 1) / (double)m->paths;
    c = cos(m->phase[n]);
    s = sin(m->phase[n]);
    z.re = c * in.re - s * in.im;
    z.im = c * in.im + s * in.re;
    m->phase[n] -= DOM_TWOPI * f / (double)m->samplerate;
    if (m->phase[n] < 0.0)
        m->phase[n] += DOM_TWOPI;
    return z;
}

static void dom_recvchar(fldi_dominoex_t *m, int c, dom_sink *pri,
    dom_sink *sec)
{
    if (!m->squelch_open)
        return;
    if (c == -1)
        return;
    if (c & 0x100)
        dom_sink_put(sec, (char)(c & 0xFF));
    else
        dom_sink_put(pri, (char)(c & 0xFF));
}

static void dom_decode_domino(fldi_dominoex_t *m, int c, dom_sink *pri,
    dom_sink *sec)
{
    int i;

    if (!(c & 0x8)) {
        if (m->symcounter <= DOM_MAXVARICODELEN) {
            int sym = 0;

            for (i = 0; i < m->symcounter; i++)
                sym |= (int)m->symbolbuf[i] << (4 * i);
            if (!m->fec && !m->staticburst && !m->outofrange)
                dom_recvchar(m, dom_varidec((unsigned int)sym), pri,
                    sec);
        }
        m->symcounter = 0;
    }
    for (i = DOM_MAXVARICODELEN - 1; i > 0; i--)
        m->symbolbuf[i] = m->symbolbuf[i - 1];
    m->symbolbuf[0] = (unsigned char)c;
    m->symcounter++;
    if (m->symcounter > DOM_MAXVARICODELEN + 1)
        m->symcounter = DOM_MAXVARICODELEN + 1;
}

static void dom_decode_mu_symbol(fldi_dominoex_t *m,
    unsigned char symbol, dom_sink *pri, dom_sink *sec)
{
    int c;
    int ch;

    m->mu_symbolpair[0] = m->mu_symbolpair[1];
    m->mu_symbolpair[1] = symbol;
    m->mu_symcounter = m->mu_symcounter ? 0 : 1;
    if (m->mu_symcounter)
        return;
    c = dom_viterbi_decode(&m->vit, m->mu_symbolpair);
    if (c == -1)
        return;
    if (!m->squelch_open)
        return;
    m->mu_datashreg = (m->mu_datashreg << 1) | (c ? 1U : 0U);
    if ((m->mu_datashreg & 7U) == 1U) {
        ch = dom_mfsk_varidec(m->mu_datashreg >> 1);
        if (m->fec) {
            dom_recvchar(m,
                (int)dom_mu_prisecchar((unsigned int)ch), pri, sec);
        }
        m->mu_datashreg = 1;
    }
}

static void dom_decode_mu_ex(fldi_dominoex_t *m, int c, dom_sink *pri,
    dom_sink *sec)
{
    unsigned char symbols[4];
    int i;

    for (i = 0; i < 4; i++) {
        symbols[3 - i] = (c & 1) ? 255 : 1;
        c /= 2;
    }
    if (m->staticburst || m->outofrange)
        symbols[3] = symbols[2] = symbols[1] = symbols[0] = 0;
    dom_interleave_symbols(&m->rxinlv, symbols);
    for (i = 0; i < 4; i++)
        dom_decode_mu_symbol(m, symbols[i], pri, sec);
}

static void dom_decode_symbol(fldi_dominoex_t *m, dom_sink *pri,
    dom_sink *sec)
{
    double fdiff = (double)(m->currsymbol - m->prev1symbol);
    int c;

    if (m->reverse)
        fdiff = -fdiff;
    fdiff /= (double)m->doublespaced;
    fdiff /= (double)m->paths;
    m->outofrange = 0;
    c = (int)floor(fdiff + 0.5) - 2;
    if (c < 0)
        c += DOM_NUMTONES;
    dom_decode_domino(m, c, pri, sec);
    dom_decode_mu_ex(m, c, pri, sec);
}

static int dom_harddecode(fldi_dominoex_t *m)
{
    int total = m->paths * m->numbins;
    double avg = 0.0;
    double max = 0.0;
    int symbol = 0;
    int i;
    int j;

    for (i = 0; i < total; i++) {
        avg += dom_abs(
            m->pipe[(size_t)m->pipeptr * (size_t)total + i]);
    }
    avg /= (double)total;
    if (avg < 1e-10)
        avg = 1e-10;
    for (i = 0; i < total; i++) {
        double cwmag;
        int count = 0;

        for (j = 1; j <= 10; j++) {
            /* Upstream indexes the pipe by the loop counter
             * rather than the rewound position. */
            cwmag = dom_abs(m->pipe[(size_t)j * (size_t)total + i]) /
                10.0;
            if (cwmag >= 50.0 * (1.0 - m->cwi) * avg)
                count++;
        }
        m->cwi_flags[i] = (count == 10) ? 1 : 0;
    }
    for (i = 0; i < total; i++) {
        if (!m->cwi_flags[i]) {
            double x = dom_abs(
                m->pipe[(size_t)m->pipeptr * (size_t)total + i]);

            avg += x;
            if (x > max) {
                max = x;
                symbol = i;
            }
        }
    }
    avg /= (double)total;
    m->staticburst = (max / avg < 1.2) ? 1 : 0;
    return symbol;
}

static void dom_synchronize(fldi_dominoex_t *m)
{
    unsigned int twosym = (unsigned int)(2 * m->symlen);
    unsigned int total = (unsigned int)(m->paths * m->numbins);
    double syn = -1.0;
    double val;
    double max = 0.0;
    unsigned int i;
    unsigned int j;

    if (m->staticburst)
        return;
    if (m->currsymbol == m->prev1symbol)
        return;
    if (m->prev1symbol == m->prev2symbol)
        return;
    j = m->pipeptr;
    for (i = 0; i < twosym; i++) {
        val = dom_abs(m->pipe[(size_t)j * (size_t)total +
            (unsigned int)m->prev1symbol]);
        if (val > max) {
            max = val;
            syn = (double)i;
        }
        j = (j + 1) % twosym;
    }
    syn = dom_movavg_run(&m->syncfilter, syn);
    m->synccounter +=
        (int)floor((syn - (double)m->symlen) /
        (double)DOM_NUMTONES + 0.5);
}

int fldi_dominoex_rx_max_chars(const fldi_dominoex_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / m->symlen + 3;
}

int fldi_dominoex_rx_feed(fldi_dominoex_t *m, const float *samples,
    int n, char *out, int cap, char *sec, int sec_cap, int *sec_n)
{
    dom_sink pri;
    dom_sink secondary;
    int i;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (sec_cap < 0 || (sec_cap > 0 && (sec == NULL || sec_n == NULL)))
        return -1;
    pri.p = out;
    pri.cap = cap;
    pri.n = 0;
    pri.trunc = 0;
    secondary.p = sec;
    secondary.cap = sec_cap;
    secondary.n = 0;
    secondary.trunc = 0;
    for (i = 0; i < n; i++) {
        dom_cmplx zref;
        dom_cmplx zsingle = { 0.0, 0.0 };
        const fldi_complex_f *zp;
        int n_out;
        int k;

        zref.re = (double)samples[i];
        zref.im = (double)samples[i];
        dom_fir_run(&m->hilbert, zref, &zref);
        zref = dom_mixer(m, 0, zref);
        if (m->filter) {
            fldi_complex_f zin;

            zin.re = (float)zref.re;
            zin.im = (float)zref.im;
            n_out = fldi_fftfilt_run(m->fft, zin, &zp);
        } else {
            zsingle = zref;
            zp = NULL;
            n_out = 1;
        }
        for (k = 0; k < n_out; k++) {
            int j;

            for (j = 0; j < m->paths; j++) {
                dom_cmplx z;
                dom_cmplx *row = m->pipe +
                    (size_t)m->pipeptr *
                    (size_t)(m->paths * m->numbins) + j;

                if (m->filter) {
                    dom_cmplx zk;

                    zk.re = (double)zp[k].re;
                    zk.im = (double)zp[k].im;
                    z = dom_mixer(m, j + 1, zk);
                } else {
                    z = dom_mixer(m, j + 1, zsingle);
                }
                dom_sfft_run(&m->binsfft[j], z, row, m->paths);
            }
            if (--m->synccounter <= 0) {
                m->synccounter = m->symlen;
                m->currsymbol = dom_harddecode(m);
                dom_decode_symbol(m, &pri, &secondary);
                dom_synchronize(m);
                m->prev2symbol = m->prev1symbol;
                m->prev1symbol = m->currsymbol;
            }
            m->pipeptr++;
            if (m->pipeptr >= (unsigned int)(2 * m->symlen))
                m->pipeptr = 0;
        }
    }
    if (sec_cap > 0)
        *sec_n = secondary.n;
    if (pri.trunc || secondary.trunc)
        return -2;
    return pri.n;
}

typedef struct {
    float *p;
    int cap;
    int n;
    int trunc;
} dom_txout;

static void dom_tx_emit(fldi_dominoex_t *m, dom_txout *t)
{
    double mult = pow(10.0, m->txlevel_db / 20.0);
    int i;

    if (mult > DOM_SIGLIMIT)
        mult = DOM_SIGLIMIT;
    for (i = 0; i < m->symlen; i++) {
        double v = m->txscratch[i] * mult;

        if (v > DOM_SIGLIMIT)
            v = DOM_SIGLIMIT;
        if (v < -DOM_SIGLIMIT)
            v = -DOM_SIGLIMIT;
        if (t->n < t->cap)
            t->p[t->n++] = (float)v;
        else
            t->trunc = 1;
    }
}

static void dom_sendtone(fldi_dominoex_t *m, int tone, dom_txout *t)
{
    double f = ((double)tone + 0.5) * m->tonespacing + m->center -
        m->bandwidth / 2.0;
    double phaseincr = DOM_TWOPI * f / (double)m->samplerate;
    int i;

    for (i = 0; i < m->symlen; i++) {
        m->txscratch[i] = cos(m->txphase);
        m->txphase -= phaseincr;
        if (m->txphase < 0.0)
            m->txphase += DOM_TWOPI;
    }
    dom_tx_emit(m, t);
}

static void dom_sendsymbol(fldi_dominoex_t *m, int sym, dom_txout *t)
{
    int tone = (m->txprevtone + 2 + sym) % DOM_NUMTONES;

    m->txprevtone = tone;
    if (m->reverse)
        tone = (DOM_NUMTONES - 1) - tone;
    dom_sendtone(m, tone, t);
}

static void dom_mu_clearbits(fldi_dominoex_t *m)
{
    int data = dom_encoder_encode(&m->enc, 0);
    int k;
    int i;

    for (k = 0; k < 100; k++) {
        for (i = 0; i < 2; i++) {
            m->bitshreg = (m->bitshreg << 1) |
                ((unsigned int)(data >> i) & 1U);
            m->mu_bitstate++;
            if (m->mu_bitstate == 4) {
                dom_interleave_bits(&m->txinlv, &m->bitshreg);
                m->mu_bitstate = 0;
                m->bitshreg = 0;
            }
        }
    }
}

static void dom_send_mu_ex(fldi_dominoex_t *m, unsigned char c,
    int secondary, dom_txout *t)
{
    const char *code;

    if (secondary)
        c = dom_mu_sec2pri(c);
    else {
        if (c == 10)
            return;
        if ((c >= 1 && c <= 7) || (c >= 9 && c <= 12) ||
            (c >= 14 && c <= 31) || (c >= 127 && c <= 159))
            c = '_';
    }
    code = dom_mfsk_varienc(c);
    while (*code) {
        int data = dom_encoder_encode(&m->enc, *code++ - '0');
        int i;

        for (i = 0; i < 2; i++) {
            m->bitshreg = (m->bitshreg << 1) |
                ((unsigned int)(data >> i) & 1U);
            m->mu_bitstate++;
            if (m->mu_bitstate == 4) {
                dom_interleave_bits(&m->txinlv, &m->bitshreg);
                dom_sendsymbol(m, (int)m->bitshreg, t);
                m->mu_bitstate = 0;
                m->bitshreg = 0;
            }
        }
    }
}

static void dom_sendchar(fldi_dominoex_t *m, unsigned char c,
    int secondary, dom_txout *t)
{
    if (m->fec) {
        dom_send_mu_ex(m, c, secondary, t);
    } else {
        const unsigned char *code = dom_varienc(c, secondary);
        int sym;

        dom_sendsymbol(m, code[0], t);
        for (sym = 1; sym < 3; sym++) {
            if (code[sym] & 0x8)
                dom_sendsymbol(m, code[sym], t);
            else
                break;
        }
    }
}

static unsigned char dom_next_secondary(fldi_dominoex_t *m)
{
    size_t len = strlen(m->secondary_text);
    unsigned char c;

    if (m->sec_ptr >= len)
        m->sec_ptr = 0;
    c = (unsigned char)m->secondary_text[m->sec_ptr];
    m->sec_ptr++;
    return c;
}

static void dom_sendidle(fldi_dominoex_t *m, dom_txout *t)
{
    dom_sendchar(m, 0, 1, t);
}

static void dom_sendsecondary(fldi_dominoex_t *m, dom_txout *t)
{
    dom_sendchar(m, dom_next_secondary(m), 1, t);
}

static void dom_flushtx(fldi_dominoex_t *m, dom_txout *t)
{
    int i;

    for (i = 0; i < 4; i++)
        dom_sendidle(m, t);
}

static int dom_tx_finish(dom_txout *t)
{
    if (t->trunc)
        return -2;
    return t->n;
}

int fldi_dominoex_tx_begin(fldi_dominoex_t *m, float *out, int cap)
{
    dom_txout t;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    m->txprevtone = 0;
    m->mu_bitstate = 0;
    m->txphase = 0.0;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    if (m->fec)
        dom_mu_clearbits(m);
    dom_sendidle(m, &t);
    dom_sendchar(m, '\r', 0, &t);
    if (m->mode != FLDI_DOMINOEX_MICRO) {
        dom_sendchar(m, 2, 0, &t);
        dom_sendchar(m, '\r', 0, &t);
    }
    return dom_tx_finish(&t);
}

int fldi_dominoex_tx_putc(fldi_dominoex_t *m, int c, float *out,
    int cap)
{
    dom_txout t;

    if (m == NULL || c < 0 || c > 255 || cap < 0 ||
        (cap > 0 && out == NULL))
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    dom_sendchar(m, (unsigned char)c, 0, &t);
    return dom_tx_finish(&t);
}

int fldi_dominoex_tx_idle(fldi_dominoex_t *m, float *out, int cap)
{
    dom_txout t;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    dom_sendsecondary(m, &t);
    return dom_tx_finish(&t);
}

int fldi_dominoex_tx_end(fldi_dominoex_t *m, float *out, int cap)
{
    dom_txout t;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    t.p = out;
    t.cap = cap;
    t.n = 0;
    t.trunc = 0;
    dom_sendchar(m, '\r', 0, &t);
    if (m->mode != FLDI_DOMINOEX_MICRO) {
        dom_sendchar(m, 4, 0, &t);
        dom_sendchar(m, '\r', 0, &t);
    }
    dom_flushtx(m, &t);
    return dom_tx_finish(&t);
}

static int dom_plain_symbols(unsigned char c, int secondary)
{
    const unsigned char *code = dom_varienc(c, secondary);
    int n = 1;
    int sym;

    for (sym = 1; sym < 3; sym++) {
        if (code[sym] & 0x8)
            n++;
        else
            break;
    }
    return n;
}

int fldi_dominoex_tx_begin_span(const fldi_dominoex_t *m)
{
    int syms;

    if (m == NULL)
        return -1;
    if (!m->fec) {
        syms = dom_plain_symbols(0, 1) +
            dom_plain_symbols('\r', 0);
        if (m->mode != FLDI_DOMINOEX_MICRO) {
            syms += dom_plain_symbols(2, 0);
            syms += dom_plain_symbols('\r', 0);
        }
        return syms * m->symlen;
    }
    syms = 2 * (int)strlen(dom_mfsk_varienc(dom_mu_sec2pri(0))) / 4;
    syms += (m->mode != FLDI_DOMINOEX_MICRO ? 3 : 1) *
        ((3 + 2 * m->fec_maxpri_bits) / 4);
    return syms * m->symlen;
}

int fldi_dominoex_tx_char_span(const fldi_dominoex_t *m)
{
    if (m == NULL)
        return -1;
    if (!m->fec)
        return 3 * m->symlen;
    return ((3 + 2 * m->fec_maxpri_bits) / 4) * m->symlen;
}

int fldi_dominoex_tx_idle_span(const fldi_dominoex_t *m)
{
    if (m == NULL)
        return -1;
    if (!m->fec)
        return 3 * m->symlen;
    return ((3 + 2 * m->fec_maxsec_bits) / 4) * m->symlen;
}

int fldi_dominoex_tx_end_span(const fldi_dominoex_t *m)
{
    int syms;

    if (m == NULL)
        return -1;
    if (!m->fec) {
        syms = dom_plain_symbols('\r', 0);
        if (m->mode != FLDI_DOMINOEX_MICRO) {
            syms += dom_plain_symbols(4, 0);
            syms += dom_plain_symbols('\r', 0);
        }
        syms += 4 * dom_plain_symbols(0, 1);
        return syms * m->symlen;
    }
    syms = (m->mode != FLDI_DOMINOEX_MICRO ? 3 : 1) *
        ((3 + 2 * m->fec_maxpri_bits) / 4);
    syms += 4 * ((3 + 2 * m->fec_maxsec_bits) / 4);
    return syms * m->symlen;
}
