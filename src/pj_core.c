/* Copyright (c) 2004-2005 Pawel Jalocha, SP9VRC.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Private shared core for the Olivia and Contestia modems, ported
 * from FLDigi 4.1.23: src/include/jalocha/pj_mfsk.h and its
 * pj_struc/pj_fht/pj_cmpx/pj_fft/pj_gray/pj_lowpass3/pj_fifo
 * headers.
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "pj_core.h"

#define PJ_MPI 3.14159265358979323846

void pj_rand_init(pj_rand_t *r)
{
    int i, f, q;

    r->s[0] = 1;
    for (i = 1; i < 31; i++) {
        long hi = (long)r->s[i - 1] / 127773L;
        long lo = (long)r->s[i - 1] % 127773L;
        long test = 16807L * lo - 2836L * hi;

        r->s[i] = (uint32_t)(test > 0 ? test : test + 2147483647L);
    }
    f = 3;
    q = 0;
    for (i = 0; i < 310; i++) {
        r->s[f] += r->s[q];
        if (++f == 31)
            f = 0;
        if (++q == 31)
            q = 0;
    }
    r->f = f;
    r->r = q;
}

int pj_rand_next(pj_rand_t *r)
{
    int32_t s;
    int out;

    r->s[r->f] += r->s[r->r];
    s = (int32_t)r->s[r->f];
    out = (int)(s >> 1) & 0x7fffffff;
    if (++r->f == 31)
        r->f = 0;
    if (++r->r == 31)
        r->r = 0;
    return out;
}

size_t pj_exp2(uint32_t x)
{
    return (size_t)1 << x;
}

size_t pj_log2(uint32_t x)
{
    uint32_t y;

    for (y = 0; x > 1; x >>= 1)
        y += 1;
    return y;
}

uint8_t pj_gray8(uint8_t binary)
{
    return (uint8_t)(binary ^ (binary >> 1));
}

uint8_t pj_binary8(uint8_t gray)
{
    gray = (uint8_t)(gray ^ (gray >> 4));
    gray = (uint8_t)(gray ^ (gray >> 2));
    gray = (uint8_t)(gray ^ (gray >> 1));
    return gray;
}

void pj_fht_d(double *data, size_t len)
{
    size_t step, ptr, ptr2;

    for (step = 1; step < len; step *= 2) {
        for (ptr = 0; ptr < len; ptr += 2 * step) {
            for (ptr2 = ptr; ptr2 - ptr < step; ptr2 += 1) {
                double bit1 = data[ptr2];
                double bit2 = data[ptr2 + step];
                double new1 = bit2 + bit1;
                double new2 = bit2 - bit1;

                data[ptr2] = new1;
                data[ptr2 + step] = new2;
            }
        }
    }
}

void pj_ifht_i8(int8_t *data, size_t len)
{
    size_t step, ptr, ptr2;

    for (step = len / 2; step != 0; step /= 2) {
        for (ptr = 0; ptr < len; ptr += 2 * step) {
            for (ptr2 = ptr; ptr2 - ptr < step; ptr2 += 1) {
                int8_t bit1 = data[ptr2];
                int8_t bit2 = data[ptr2 + step];
                int8_t new1 = (int8_t)(bit1 - bit2);
                int8_t new2 = (int8_t)(bit1 + bit2);

                data[ptr2] = new1;
                data[ptr2 + step] = new2;
            }
        }
    }
}

void pj_lp3_process(pj_lp3_t *f, double inp, double weight)
{
    double d1, d2, d3;

    weight *= 2.0;
    d1 = inp - f->o1;
    d2 = f->o1 - f->o2;
    d3 = f->o2 - f->out;
    d1 *= weight;
    f->o1 += d1;
    d2 *= weight;
    f->o2 += d2;
    d3 *= weight;
    f->out += d3;
    d3 *= 0.1;
    f->o2 += d3;
}

void pj_lp3_set(pj_lp3_t *f, double level)
{
    f->o1 = level;
    f->o2 = level;
    f->out = level;
}

void pj_fifo8_init(pj_fifo8_t *f)
{
    f->data = NULL;
    f->len = 0;
    f->rptr = 0;
    f->wptr = 0;
}

void pj_fifo8_free(pj_fifo8_t *f)
{
    free(f->data);
    f->data = NULL;
}

int pj_fifo8_preset(pj_fifo8_t *f)
{
    free(f->data);
    f->data = (uint8_t *)malloc(f->len * sizeof(*f->data));
    if (f->data == NULL)
        return -1;
    pj_fifo8_reset(f);
    return 0;
}

void pj_fifo8_reset(pj_fifo8_t *f)
{
    f->rptr = 0;
    f->wptr = 0;
}

int pj_fifo8_write(pj_fifo8_t *f, uint8_t val)
{
    size_t newptr = f->wptr + 1;

    if (newptr >= f->len)
        newptr = 0;
    if (newptr == f->rptr)
        return 0;
    f->data[f->wptr] = val;
    f->wptr = newptr;
    return 1;
}

int pj_fifo8_read(pj_fifo8_t *f, uint8_t *val)
{
    if (f->rptr == f->wptr)
        return 0;
    *val = f->data[f->rptr];
    if (++f->rptr >= f->len)
        f->rptr = 0;
    return 1;
}

int pj_fifo8_empty(pj_fifo8_t *f)
{
    return f->rptr == f->wptr;
}

size_t pj_fifo8_ready(pj_fifo8_t *f)
{
    if (f->wptr >= f->rptr)
        return f->wptr - f->rptr;
    return f->wptr + f->len - f->rptr;
}

void pj_syncbuf_init(pj_syncbuf_t *b)
{
    b->data = NULL;
    b->width = 0;
    b->len = 0;
    b->ptr = 0;
}

void pj_syncbuf_free(pj_syncbuf_t *b)
{
    free(b->data);
    b->data = NULL;
}

int pj_syncbuf_preset(pj_syncbuf_t *b)
{
    free(b->data);
    b->data = (pj_lp3_t *)malloc(b->width * b->len * sizeof(*b->data));
    if (b->data == NULL)
        return -1;
    b->ptr = 0;
    return 0;
}

void pj_syncbuf_clear(pj_syncbuf_t *b)
{
    size_t i;

    for (i = 0; i < b->width * b->len; i++)
        pj_lp3_set(&b->data[i], 0.0);
}

pj_lp3_t *pj_syncbuf_abs(pj_syncbuf_t *b, size_t idx)
{
    return b->data + (idx % b->len) * b->width;
}

pj_lp3_t *pj_syncbuf_curr(pj_syncbuf_t *b)
{
    return b->data + b->ptr * b->width;
}

void pj_syncbuf_inc(pj_syncbuf_t *b)
{
    if (++b->ptr >= b->len)
        b->ptr = 0;
}

void pj_pipebuf_init(pj_pipebuf_t *b)
{
    b->data = NULL;
    b->width = 0;
    b->len = 0;
    b->ptr = 0;
}

void pj_pipebuf_free(pj_pipebuf_t *b)
{
    free(b->data);
    b->data = NULL;
}

int pj_pipebuf_preset(pj_pipebuf_t *b)
{
    free(b->data);
    b->data = (uint64_t *)malloc(b->width * b->len * sizeof(*b->data));
    if (b->data == NULL)
        return -1;
    b->ptr = 0;
    return 0;
}

void pj_pipebuf_clear(pj_pipebuf_t *b)
{
    memset(b->data, 0, b->width * b->len * sizeof(*b->data));
}

uint64_t *pj_pipebuf_curr(pj_pipebuf_t *b)
{
    return b->data + b->ptr * b->width;
}

void pj_pipebuf_inc(pj_pipebuf_t *b)
{
    if (++b->ptr >= b->len)
        b->ptr = 0;
}

void pj_box_init(pj_box_t *f)
{
    f->tap = NULL;
    f->output = 0.0;
    f->len = 0;
    f->ptr = 0;
}

void pj_box_free(pj_box_t *f)
{
    free(f->tap);
    f->tap = NULL;
}

int pj_box_preset(pj_box_t *f)
{
    size_t i;

    free(f->tap);
    f->tap = (double *)malloc(f->len * sizeof(*f->tap));
    if (f->tap == NULL)
        return -1;
    for (i = 0; i < f->len; i++)
        f->tap[i] = 0.0;
    f->output = 0.0;
    f->ptr = 0;
    return 0;
}

void pj_box_process(pj_box_t *f, double inp)
{
    f->output -= f->tap[f->ptr];
    f->output += inp;
    f->tap[f->ptr] = inp;
    f->ptr += 1;
    if (f->ptr >= f->len)
        f->ptr -= f->len;
}

void pj_seq_init(pj_seq_t *s)
{
    s->elem = NULL;
    s->len = 0;
    s->space = 0;
}

void pj_seq_free(pj_seq_t *s)
{
    free(s->elem);
    s->elem = NULL;
}

int pj_seq_ensure(pj_seq_t *s, size_t req)
{
    double *nptr;

    if (req <= s->space)
        return 0;
    nptr = (double *)malloc(req * sizeof(*nptr));
    if (nptr == NULL)
        return -1;
    memcpy(nptr, s->elem, s->len * sizeof(*nptr));
    free(s->elem);
    s->elem = nptr;
    s->space = req;
    return 0;
}

void pj_seq_delete(pj_seq_t *s, size_t idx, size_t len)
{
    size_t move = s->len - (idx + len);

    memmove(s->elem + idx, s->elem + idx + len,
        move * sizeof(*s->elem));
    s->len -= len;
}

void pj_seq_clear(pj_seq_t *s)
{
    s->len = 0;
}

void pj_fft_init(pj_fft_t *f)
{
    f->twiddle = NULL;
    f->bitrev = NULL;
    f->len = 0;
}

void pj_fft_free(pj_fft_t *f)
{
    free(f->twiddle);
    free(f->bitrev);
    f->twiddle = NULL;
    f->bitrev = NULL;
    f->len = 0;
}

int pj_fft_preset(pj_fft_t *f, size_t len)
{
    size_t idx, ridx, mask, rmask;
    size_t check, quarter;

    if (len < 4)
        goto error;
    check = len;
    while ((check & 1) == 0)
        check >>= 1;
    if (check != 1)
        goto error;
    free(f->twiddle);
    free(f->bitrev);
    f->bitrev = (size_t *)malloc(len * sizeof(*f->bitrev));
    f->twiddle = (pj_cmpx_t *)malloc(len * sizeof(*f->twiddle));
    if (f->bitrev == NULL || f->twiddle == NULL)
        goto error;
    f->len = len;
    quarter = len / 4;
    for (idx = 0; idx < quarter; idx++) {
        double phase = (2.0 * PJ_MPI * (double)idx) / (double)len;

        f->twiddle[idx].re = cos(phase);
        f->twiddle[idx].im = sin(phase);
    }
    for (; idx < len; idx++) {
        f->twiddle[idx].re = -f->twiddle[idx - quarter].im;
        f->twiddle[idx].im = f->twiddle[idx - quarter].re;
    }
    for (ridx = 0, idx = 0; idx < len; idx++) {
        for (ridx = 0, mask = len / 2, rmask = 1; mask;
            mask >>= 1, rmask <<= 1) {
            if (idx & mask)
                ridx |= rmask;
        }
        f->bitrev[idx] = ridx;
    }
    return 0;
error:
    pj_fft_free(f);
    return -1;
}

static void pj_fft_scramble(pj_fft_t *f, pj_cmpx_t *x)
{
    size_t idx, ridx;
    pj_cmpx_t tmp;

    for (idx = 0; idx < f->len; idx++) {
        if ((ridx = f->bitrev[idx]) > idx) {
            tmp = x[idx];
            x[idx] = x[ridx];
            x[ridx] = tmp;
        }
    }
}

static void pj_fft_butterfly(pj_cmpx_t *x0, pj_cmpx_t *x1,
    const pj_cmpx_t *w)
{
    double w_re = x1->re * w->re + x1->im * w->im;
    double w_im = -x1->re * w->im + x1->im * w->re;

    x1->re = x0->re - w_re;
    x1->im = x0->im - w_im;
    x0->re = x0->re + w_re;
    x0->im = x0->im + w_im;
}

static void pj_fft_coreproc(pj_fft_t *f, pj_cmpx_t *x)
{
    size_t groups, gsize2, group, bf, tidx;
    size_t half = f->len / 2;

    for (bf = 0; bf < f->len; bf += 2) {
        double t_re = x[bf + 1].re;
        double t_im = x[bf + 1].im;

        x[bf + 1].re = x[bf].re - x[bf + 1].re;
        x[bf + 1].im = x[bf].im - x[bf + 1].im;
        x[bf].re += t_re;
        x[bf].im += t_im;
    }
    for (groups = half / 2, gsize2 = 2; groups; groups >>= 1,
        gsize2 <<= 1) {
        for (group = 0, bf = 0; group < groups; group++,
            bf += gsize2) {
            for (tidx = 0; tidx < half; tidx += groups, bf++)
                pj_fft_butterfly(&x[bf], &x[bf + gsize2],
                    &f->twiddle[tidx]);
        }
    }
}

void pj_fft_process(pj_fft_t *f, pj_cmpx_t *data)
{
    pj_fft_scramble(f, data);
    pj_fft_coreproc(f, data);
}

void pj_fft_separ(pj_fft_t *f, const pj_cmpx_t *in, pj_cmpx_t *re,
    pj_cmpx_t *im)
{
    size_t idx, half = f->len / 2;

    re[0].re = in[0].re;
    im[0].re = in[0].im;
    for (idx = 1; idx < half; idx++) {
        re[idx].re = in[idx].re + in[f->len - idx].re;
        re[idx].im = in[idx].im - in[f->len - idx].im;
        im[idx].re = in[idx].im + in[f->len - idx].im;
        im[idx].im = -in[idx].re + in[f->len - idx].re;
    }
    re[0].im = in[half].re;
    im[0].im = in[half].im;
}

void pj_fft_join(pj_fft_t *f, const pj_cmpx_t *re,
    const pj_cmpx_t *im, pj_cmpx_t *out)
{
    size_t idx, half = f->len / 2;

    out[0].re = 2.0 * re[0].re;
    out[0].im = 2.0 * im[0].re;
    for (idx = 1; idx < half; idx++) {
        out[idx].re = re[idx].re + im[idx].im;
        out[idx].im = -re[idx].im + im[idx].re;
        out[f->len - idx].re = re[idx].re - im[idx].im;
        out[f->len - idx].im = re[idx].im + im[idx].re;
    }
    out[half].re = 2.0 * re[0].im;
    out[half].im = 2.0 * im[0].im;
}

void pj_conv_init(pj_conv_t *c)
{
    c->filter_shape = NULL;
    c->input_tap = NULL;
    pj_conv_default(c);
}

void pj_conv_free(pj_conv_t *c)
{
    free(c->filter_shape);
    c->filter_shape = NULL;
    free(c->input_tap);
    c->input_tap = NULL;
}

void pj_conv_default(pj_conv_t *c)
{
    c->tap_len = 16;
    c->over_sampling = 16;
    c->upper_freq = 3.0 / 8.0;
    c->output_rate = 1.0;
}

int pj_conv_preset(pj_conv_t *c)
{
    size_t idx;

    c->tap_len =
        pj_exp2((uint32_t)pj_log2((uint32_t)c->tap_len));
    c->filter_len = c->tap_len * c->over_sampling;
    free(c->filter_shape);
    free(c->input_tap);
    c->filter_shape =
        (double *)malloc(c->filter_len * sizeof(*c->filter_shape));
    c->input_tap =
        (double *)malloc(c->tap_len * sizeof(*c->input_tap));
    if (c->filter_shape == NULL || c->input_tap == NULL) {
        pj_conv_free(c);
        return -1;
    }
    for (idx = 0; idx < c->filter_len; idx++) {
        double phase = (PJ_MPI *
            (double)(2 * (int)idx - (int)c->filter_len)) /
            (double)c->filter_len;
        double window = 0.35875 + 0.48829 * cos(phase) +
            0.14128 * cos(2.0 * phase) + 0.01168 * cos(3.0 * phase);
        double filter = 1.0;

        if (phase != 0.0) {
            phase *= c->upper_freq * (double)c->tap_len;
            filter = sin(phase) / phase;
        }
        c->filter_shape[idx] = window * filter;
    }
    pj_conv_reset(c);
    return 0;
}

void pj_conv_reset(pj_conv_t *c)
{
    size_t idx;

    c->input_wrap = c->tap_len - 1;
    for (idx = 0; idx < c->tap_len; idx++)
        c->input_tap[idx] = 0.0;
    c->input_ptr = 0;
    c->output_time = 0.0;
    c->output_period =
        (double)c->over_sampling / c->output_rate;
    c->output_before = 0.0;
    c->output_after = 0.0;
    c->output_ptr = 0;
}

static double pj_conv_convolute(pj_conv_t *c, size_t shift)
{
    double sum = 0.0;
    size_t idx;

    shift = (c->over_sampling - 1) - shift;
    idx = c->input_ptr;
    for (; shift < c->filter_len; shift += c->over_sampling) {
        sum += c->input_tap[idx] * c->filter_shape[shift];
        idx += 1;
        idx &= c->input_wrap;
    }
    return sum;
}

int pj_conv_process(pj_conv_t *c, const double *in, size_t n,
    double *out)
{
    size_t out_len = 0;

    for (;;) {
        if (c->output_ptr) {
            size_t idx = (size_t)floor(c->output_time) + 1;
            double weight;

            if (idx >= c->over_sampling) {
                if (n == 0)
                    break;
                c->input_tap[c->input_ptr] = *in;
                c->input_ptr += 1;
                c->input_ptr &= c->input_wrap;
                in++;
                n -= 1;
                idx -= c->over_sampling;
                c->output_time -= (double)c->over_sampling;
            }
            c->output_after = pj_conv_convolute(c, idx);
            weight = (double)idx - c->output_time;
            *out = weight * c->output_before +
                (1.0 - weight) * c->output_after;
            out++;
            out_len += 1;
            c->output_ptr = 0;
        } else {
            size_t idx =
                (size_t)floor(c->output_time + c->output_period);

            if (idx >= c->over_sampling) {
                if (n == 0)
                    break;
                c->input_tap[c->input_ptr] = *in;
                c->input_ptr += 1;
                c->input_ptr &= c->input_wrap;
                in++;
                n -= 1;
                idx -= c->over_sampling;
                c->output_time -= (double)c->over_sampling;
            }
            c->output_before = pj_conv_convolute(c, idx);
            c->output_time += c->output_period;
            c->output_ptr = 1;
        }
    }
    return (int)out_len;
}

int pj_conv_process_seq(pj_conv_t *c, const double *in, size_t n,
    pj_seq_t *out)
{
    size_t start = out->len;
    size_t max_out =
        (size_t)ceil((double)n * c->output_rate + 2.0);
    int out_len;

    if (pj_seq_ensure(out, start + max_out) < 0)
        return -1;
    out_len = pj_conv_process(c, in, n, out->elem + start);
    out->len += (size_t)out_len;
    return out_len;
}

#define PJ_CARRIER_SEPAR 2

static const double pj_symbol_freq_shape[] = { 1.0, 1.0 };

void pj_mod_init(pj_mod_t *m)
{
    m->cos_table = NULL;
    m->out_tap = NULL;
    pj_rand_init(&m->rand);
    pj_mod_default(m);
}

void pj_mod_free(pj_mod_t *m)
{
    free(m->cos_table);
    m->cos_table = NULL;
    free(m->out_tap);
    m->out_tap = NULL;
}

void pj_mod_default(pj_mod_t *m)
{
    m->symbol_len = 512;
    m->first_carrier = 32;
    m->bits_per_symbol = 5;
    m->reverse = 0;
    m->use_gray = 1;
}

int pj_mod_preset(pj_mod_t *m)
{
    size_t idx;

    m->carriers = pj_exp2((uint32_t)m->bits_per_symbol);
    m->symbol_separ = m->symbol_len / 2;
    free(m->cos_table);
    m->cos_table =
        (double *)malloc(m->symbol_len * sizeof(*m->cos_table));
    if (m->cos_table == NULL)
        goto error;
    for (idx = 0; idx < m->symbol_len; idx++)
        m->cos_table[idx] =
            cos((2.0 * PJ_MPI * (double)idx) / (double)m->symbol_len);
    free(m->out_tap);
    m->out_tap =
        (double *)malloc(m->symbol_len * sizeof(*m->out_tap));
    if (m->out_tap == NULL)
        goto error;
    for (idx = 0; idx < m->symbol_len; idx++)
        m->out_tap[idx] = 0.0;
    m->tap_ptr = 0;
    m->wrap_mask = m->symbol_len - 1;
    m->symbol_phase = 0;
    return 0;
error:
    pj_mod_free(m);
    return -1;
}

static void pj_mod_add_symbol(pj_mod_t *m, int freq, int phase)
{
    size_t time;

    for (time = 0; time < m->symbol_len; time++) {
        double shape = 1.0 - m->cos_table[time];

        m->out_tap[m->tap_ptr] += m->cos_table[(size_t)phase] * shape;
        phase += freq;
        phase &= (int)m->wrap_mask;
        m->tap_ptr += 1;
        m->tap_ptr &= m->wrap_mask;
    }
}

void pj_mod_send(pj_mod_t *m, uint8_t symbol)
{
    int freq, shift, differ;

    if (m->use_gray)
        symbol = pj_gray8(symbol);
    if (m->reverse == 1) {
        int first = (int)m->first_carrier - 2;

        freq = first - (int)PJ_CARRIER_SEPAR * (int)symbol;
    } else {
        freq = (int)m->first_carrier +
            (int)PJ_CARRIER_SEPAR * (int)symbol;
    }
    shift = (int)(m->symbol_separ / 2) - (int)(m->symbol_len / 2);
    m->symbol_phase += freq * shift;
    m->symbol_phase &= (int)m->wrap_mask;
    pj_mod_add_symbol(m, freq, m->symbol_phase);
    shift = (int)(m->symbol_separ / 2) + (int)(m->symbol_len / 2);
    m->symbol_phase += freq * shift;
    m->symbol_phase &= (int)m->wrap_mask;
    differ = (int)(m->symbol_len / 4);
    if (pj_rand_next(&m->rand) & 1)
        differ = -differ;
    m->symbol_phase += differ;
    m->symbol_phase &= (int)m->wrap_mask;
}

int pj_mod_output(pj_mod_t *m, double *out)
{
    size_t idx;

    for (idx = 0; idx < m->symbol_separ; idx++) {
        out[idx] = m->out_tap[m->tap_ptr];
        m->out_tap[m->tap_ptr] = 0.0;
        m->tap_ptr += 1;
        m->tap_ptr &= m->wrap_mask;
    }
    return (int)m->symbol_separ;
}

void pj_demod_init(pj_demod_t *d)
{
    d->inp_tap = NULL;
    d->symbol_shape = NULL;
    d->fft_buff = NULL;
    d->spectra[0] = NULL;
    d->spectra[1] = NULL;
    d->energy[0] = NULL;
    d->energy[1] = NULL;
    pj_fft_init(&d->fft);
    pj_demod_default(d);
}

void pj_demod_free(pj_demod_t *d)
{
    free(d->inp_tap);
    d->inp_tap = NULL;
    free(d->symbol_shape);
    d->symbol_shape = NULL;
    free(d->fft_buff);
    d->fft_buff = NULL;
    free(d->spectra[0]);
    d->spectra[0] = NULL;
    free(d->spectra[1]);
    d->spectra[1] = NULL;
    free(d->energy[0]);
    d->energy[0] = NULL;
    free(d->energy[1]);
    d->energy[1] = NULL;
    pj_fft_free(&d->fft);
}

void pj_demod_default(pj_demod_t *d)
{
    d->symbol_len = 512;
    d->first_carrier = 32;
    d->bits_per_symbol = 5;
    d->use_gray = 1;
    d->decode_margin = 32;
    d->reverse = 0;
    d->equalizer_depth = 0;
}

int pj_demod_preset(pj_demod_t *d)
{
    double shape_scale;
    size_t time, freq;

    d->carriers = pj_exp2((uint32_t)d->bits_per_symbol);
    d->wrap_mask = d->symbol_len - 1;
    shape_scale = 1.0 / (double)d->symbol_len;
    free(d->inp_tap);
    d->inp_tap =
        (double *)malloc(d->symbol_len * sizeof(*d->inp_tap));
    if (d->inp_tap == NULL)
        goto error;
    memset(d->inp_tap, 0, d->symbol_len * sizeof(*d->inp_tap));
    d->inp_ptr = 0;
    if (pj_fft_preset(&d->fft, d->symbol_len) < 0)
        goto error;
    free(d->fft_buff);
    d->fft_buff =
        (pj_cmpx_t *)malloc(d->symbol_len * sizeof(*d->fft_buff));
    if (d->fft_buff == NULL)
        goto error;
    d->symbol_separ = d->symbol_len / 2;
    d->symbol_separ2 = d->symbol_separ / 2;
    free(d->symbol_shape);
    d->symbol_shape =
        (double *)malloc(d->symbol_len * sizeof(*d->symbol_shape));
    if (d->symbol_shape == NULL)
        goto error;
    for (time = 0; time < d->symbol_len; time++)
        d->symbol_shape[time] = pj_symbol_freq_shape[0];
    for (freq = 1;
        freq < sizeof(pj_symbol_freq_shape) /
            sizeof(pj_symbol_freq_shape[0]);
        freq++) {
        double ampl = pj_symbol_freq_shape[freq];
        size_t phase = 0;

        if (freq & 1)
            ampl = -ampl;
        for (time = 0; time < d->symbol_len; time++) {
            d->symbol_shape[time] += ampl * d->fft.twiddle[phase].re;
            phase += freq;
            if (phase >= d->symbol_len)
                phase -= d->symbol_len;
        }
    }
    for (time = 0; time < d->symbol_len; time++)
        d->symbol_shape[time] *= shape_scale;
    d->spectra_len = d->symbol_len / 2;
    free(d->spectra[0]);
    d->spectra[0] =
        (pj_cmpx_t *)malloc(d->spectra_len * sizeof(*d->spectra[0]));
    free(d->spectra[1]);
    d->spectra[1] =
        (pj_cmpx_t *)malloc(d->spectra_len * sizeof(*d->spectra[1]));
    if (d->spectra[0] == NULL || d->spectra[1] == NULL)
        goto error;
    if (d->decode_margin > d->first_carrier)
        d->decode_margin = d->first_carrier;
    d->decode_width =
        (d->carriers * PJ_CARRIER_SEPAR - 1) + 2 * d->decode_margin;
    free(d->energy[0]);
    d->energy[0] =
        (double *)malloc(d->decode_width * sizeof(*d->energy[0]));
    free(d->energy[1]);
    d->energy[1] =
        (double *)malloc(d->decode_width * sizeof(*d->energy[1]));
    if (d->energy[0] == NULL || d->energy[1] == NULL)
        goto error;
    return 0;
error:
    pj_demod_free(d);
    return -1;
}

void pj_demod_process(pj_demod_t *d, const double *in)
{
    size_t in_idx, time, idx;

    for (in_idx = 0; in_idx < d->symbol_separ2; in_idx++) {
        d->inp_tap[d->inp_ptr] = in[in_idx];
        d->inp_ptr += 1;
        d->inp_ptr &= d->wrap_mask;
    }
    for (time = 0; time < d->symbol_len; time++) {
        d->fft_buff[time].re =
            d->inp_tap[d->inp_ptr] * d->symbol_shape[time];
        d->inp_ptr += 1;
        d->inp_ptr &= d->wrap_mask;
    }
    for (; in_idx < d->symbol_separ; in_idx++) {
        d->inp_tap[d->inp_ptr] = in[in_idx];
        d->inp_ptr += 1;
        d->inp_ptr &= d->wrap_mask;
    }
    for (time = 0; time < d->symbol_len; time++) {
        d->fft_buff[time].im =
            d->inp_tap[d->inp_ptr] * d->symbol_shape[time];
        d->inp_ptr += 1;
        d->inp_ptr &= d->wrap_mask;
    }
    pj_fft_process(&d->fft, d->fft_buff);
    pj_fft_separ(&d->fft, d->fft_buff, d->spectra[0], d->spectra[1]);
    if (d->reverse == 1) {
        size_t freq = d->first_carrier;

        for (idx = 0; idx < d->decode_width; idx++, freq--) {
            d->energy[0][idx] = d->spectra[0][freq].re *
                    d->spectra[0][freq].re +
                d->spectra[0][freq].im * d->spectra[0][freq].im;
            d->energy[1][idx] = d->spectra[1][freq].re *
                    d->spectra[1][freq].re +
                d->spectra[1][freq].im * d->spectra[1][freq].im;
        }
    } else {
        size_t freq = d->first_carrier - d->decode_margin;

        for (idx = 0; idx < d->decode_width; idx++, freq++) {
            d->energy[0][idx] = d->spectra[0][freq].re *
                    d->spectra[0][freq].re +
                d->spectra[0][freq].im * d->spectra[0][freq].im;
            d->energy[1][idx] = d->spectra[1][freq].re *
                    d->spectra[1][freq].re +
                d->spectra[1][freq].im * d->spectra[1][freq].im;
        }
    }
}

void pj_demod_softdec(pj_demod_t *d, double *symbol, size_t slice,
    int freq_offset)
{
    double *eptr;
    double total = 0.0;
    size_t bit, idx, freq = 0;

    for (bit = 0; bit < d->bits_per_symbol; bit++)
        symbol[bit] = 0.0;
    eptr = d->energy[slice] + (d->decode_margin + (size_t)freq_offset);
    for (idx = 0; idx < d->carriers; idx++) {
        uint8_t sym = (uint8_t)idx;
        double energy;
        uint8_t mask = 1;

        if (d->use_gray)
            sym = pj_binary8(sym);
        energy = eptr[freq];
        energy *= energy;
        total += energy;
        for (bit = 0; bit < d->bits_per_symbol; bit++) {
            if (sym & mask)
                symbol[bit] -= energy;
            else
                symbol[bit] += energy;
            mask = (uint8_t)(mask << 1);
        }
        freq += PJ_CARRIER_SEPAR;
    }
    if (total > 0.0) {
        for (bit = 0; bit < d->bits_per_symbol; bit++)
            symbol[bit] /= total;
    }
}

#define PJ_SCRAMBLE_OLIVIA UINT64_C(0xE257E6D0291574EC)
#define PJ_SCRAMBLE_CONTESTIA UINT64_C(0xEDB88320)

void pj_fecenc_init(pj_fecenc_t *e)
{
    e->fht_buffer = NULL;
    e->output_block = NULL;
    pj_fecenc_default(e);
}

void pj_fecenc_free(pj_fecenc_t *e)
{
    free(e->fht_buffer);
    e->fht_buffer = NULL;
    free(e->output_block);
    e->output_block = NULL;
}

void pj_fecenc_default(pj_fecenc_t *e)
{
    e->contestia = 0;
    e->bits_per_symbol = 5;
    e->bits_per_character = 7;
    e->scrambling_code = PJ_SCRAMBLE_OLIVIA;
}

int pj_fecenc_preset(pj_fecenc_t *e)
{
    if (e->contestia) {
        e->scrambling_code = PJ_SCRAMBLE_CONTESTIA;
        e->bits_per_character = 6;
    } else {
        e->scrambling_code = PJ_SCRAMBLE_OLIVIA;
        e->bits_per_character = 7;
    }
    e->symbols = (size_t)1 << e->bits_per_symbol;
    e->symbols_per_block = pj_exp2((uint32_t)(e->bits_per_character - 1));
    free(e->fht_buffer);
    e->fht_buffer =
        (int8_t *)malloc(e->symbols_per_block * sizeof(*e->fht_buffer));
    free(e->output_block);
    e->output_block = (uint8_t *)malloc(
        e->symbols_per_block * sizeof(*e->output_block));
    if (e->fht_buffer == NULL || e->output_block == NULL) {
        pj_fecenc_free(e);
        return -1;
    }
    return 0;
}

static void pj_fecenc_encode_char(pj_fecenc_t *e, uint8_t code)
{
    uint8_t mask = (uint8_t)((e->symbols_per_block << 1) - 1);
    size_t time_bit;

    if (e->contestia) {
        if (code >= 'a' && code <= 'z')
            code = (uint8_t)(code + ('A' - 'a'));
        if (code == ' ')
            code = 59;
        else if (code == '\r')
            code = 60;
        else if (code == '\n')
            code = 0;
        else if (code >= 33 && code <= 90)
            code = (uint8_t)(code - 32);
        else if (code == 8)
            code = 61;
        else if (code == 0)
            code = 0;
        else
            code = (uint8_t)('?' - 32);
    } else {
        code = (uint8_t)(code & mask);
    }
    for (time_bit = 0; time_bit < e->symbols_per_block; time_bit++)
        e->fht_buffer[time_bit] = 0;
    if (code < e->symbols_per_block)
        e->fht_buffer[code] = 1;
    else
        e->fht_buffer[code - e->symbols_per_block] = -1;
    pj_ifht_i8(e->fht_buffer, e->symbols_per_block);
}

static void pj_fecenc_scramble(pj_fecenc_t *e, size_t code_offset)
{
    size_t time_bit;
    size_t wrap = e->symbols_per_block - 1;
    size_t code_bit = code_offset & wrap;

    for (time_bit = 0; time_bit < e->symbols_per_block; time_bit++) {
        uint64_t code_mask = (uint64_t)1 << code_bit;

        if (e->scrambling_code & code_mask)
            e->fht_buffer[time_bit] = -e->fht_buffer[time_bit];
        code_bit += 1;
        code_bit &= wrap;
    }
}

void pj_fecenc_encode(pj_fecenc_t *e, const uint8_t *in)
{
    size_t freq_bit, time_bit;
    size_t nshift = e->contestia ? 5 : 13;

    for (time_bit = 0; time_bit < e->symbols_per_block; time_bit++)
        e->output_block[time_bit] = 0;
    for (freq_bit = 0; freq_bit < e->bits_per_symbol; freq_bit++) {
        size_t rotate = 0;

        pj_fecenc_encode_char(e, in[freq_bit]);
        pj_fecenc_scramble(e, freq_bit * nshift);
        for (time_bit = 0; time_bit < e->symbols_per_block;
            time_bit++) {
            if (e->fht_buffer[time_bit] < 0) {
                size_t bit = freq_bit + rotate;
                uint8_t mask;

                if (bit >= e->bits_per_symbol)
                    bit -= e->bits_per_symbol;
                mask = (uint8_t)((uint8_t)1 << bit);
                e->output_block[time_bit] =
                    (uint8_t)(e->output_block[time_bit] | mask);
            }
            rotate += 1;
            if (rotate >= e->bits_per_symbol)
                rotate -= e->bits_per_symbol;
        }
    }
}

void pj_softdec_init(pj_softdec_t *d)
{
    d->input_buffer = NULL;
    d->fht_buffer = NULL;
    d->output_block = NULL;
    pj_softdec_default(d);
}

void pj_softdec_free(pj_softdec_t *d)
{
    free(d->input_buffer);
    d->input_buffer = NULL;
    free(d->fht_buffer);
    d->fht_buffer = NULL;
    free(d->output_block);
    d->output_block = NULL;
}

void pj_softdec_default(pj_softdec_t *d)
{
    d->contestia = 0;
    d->bits_per_symbol = 5;
    d->bits_per_character = 7;
    d->scrambling_code = PJ_SCRAMBLE_OLIVIA;
}

int pj_softdec_preset(pj_softdec_t *d)
{
    if (d->contestia) {
        d->bits_per_character = 6;
        d->scrambling_code = PJ_SCRAMBLE_CONTESTIA;
    } else {
        d->bits_per_character = 7;
        d->scrambling_code = PJ_SCRAMBLE_OLIVIA;
    }
    d->symbols = (size_t)1 << d->bits_per_symbol;
    d->symbols_per_block =
        pj_exp2((uint32_t)(d->bits_per_character - 1));
    d->input_len = d->symbols_per_block * d->bits_per_symbol;
    free(d->input_buffer);
    d->input_buffer =
        (double *)malloc(d->input_len * sizeof(*d->input_buffer));
    free(d->fht_buffer);
    d->fht_buffer = (double *)malloc(
        d->symbols_per_block * sizeof(*d->fht_buffer));
    free(d->output_block);
    d->output_block = (uint8_t *)malloc(
        d->bits_per_symbol * sizeof(*d->output_block));
    if (d->input_buffer == NULL || d->fht_buffer == NULL ||
        d->output_block == NULL) {
        pj_softdec_free(d);
        return -1;
    }
    pj_softdec_reset(d);
    return 0;
}

int pj_softdec_preset_copy(pj_softdec_t *d, const pj_softdec_t *ref)
{
    d->bits_per_symbol = ref->bits_per_symbol;
    return pj_softdec_preset(d);
}

void pj_softdec_reset(pj_softdec_t *d)
{
    size_t idx;

    for (idx = 0; idx < d->input_len; idx++)
        d->input_buffer[idx] = 0.0;
    d->input_ptr = 0;
}

void pj_softdec_input(pj_softdec_t *d, const double *symbol)
{
    size_t freq_bit;

    for (freq_bit = 0; freq_bit < d->bits_per_symbol; freq_bit++) {
        d->input_buffer[d->input_ptr] = symbol[freq_bit];
        d->input_ptr += 1;
    }
    if (d->input_ptr >= d->input_len)
        d->input_ptr -= d->input_len;
}

static void pj_softdec_decode_char(pj_softdec_t *d, size_t freq_bit)
{
    size_t time_bit;
    size_t ptr = d->input_ptr;
    size_t rotate = freq_bit;
    size_t wrap = d->symbols_per_block - 1;
    size_t nshift = d->contestia ? 5 : 13;
    size_t code_bit = (freq_bit * nshift) & wrap;
    double peak = 0.0;
    size_t peak_pos = 0;
    double sqrsum = 0.0;
    double signal;
    uint8_t code;

    for (time_bit = 0; time_bit < d->symbols_per_block; time_bit++) {
        double bit = d->input_buffer[ptr + rotate];
        uint64_t code_mask = (uint64_t)1 << code_bit;

        if (d->scrambling_code & code_mask)
            bit = -bit;
        d->fht_buffer[time_bit] = bit;
        code_bit += 1;
        code_bit &= wrap;
        rotate += 1;
        if (rotate >= d->bits_per_symbol)
            rotate -= d->bits_per_symbol;
        ptr += d->bits_per_symbol;
        if (ptr >= d->input_len)
            ptr -= d->input_len;
    }
    pj_fht_d(d->fht_buffer, d->symbols_per_block);
    for (time_bit = 0; time_bit < d->symbols_per_block; time_bit++) {
        signal = d->fht_buffer[time_bit];
        sqrsum += signal * signal;
        if (fabs(signal) > fabs(peak)) {
            peak = signal;
            peak_pos = time_bit;
        }
    }
    code = (uint8_t)peak_pos;
    if (peak < 0.0)
        code = (uint8_t)(code + d->symbols_per_block);
    sqrsum -= peak * peak;
    if (d->contestia && code > 0) {
        if (code == 59)
            code = (uint8_t)' ';
        else if (code == 60)
            code = (uint8_t)'\r';
        else if (code == 61)
            code = 8;
        else
            code = (uint8_t)(code + 32);
    }
    d->output_block[freq_bit] = code;
    d->noise_energy +=
        (float)sqrsum / (float)(d->symbols_per_block - 1);
    d->signal = (float)(d->signal + fabs(peak));
}

void pj_softdec_process(pj_softdec_t *d)
{
    size_t freq_bit;

    d->signal = 0.0f;
    d->noise_energy = 0.0f;
    for (freq_bit = 0; freq_bit < d->bits_per_symbol; freq_bit++)
        pj_softdec_decode_char(d, freq_bit);
    d->signal /= (float)d->bits_per_symbol;
    d->noise_energy /= (float)d->bits_per_symbol;
}

size_t pj_softdec_output(pj_softdec_t *d, uint64_t *packed)
{
    size_t freq_bit;
    uint64_t out = 0;

    for (freq_bit = d->bits_per_symbol; freq_bit > 0;) {
        out <<= 8;
        freq_bit--;
        out |= d->output_block[freq_bit];
    }
    *packed = out;
    return d->bits_per_symbol;
}

void pj_inproc_init(pj_inproc_t *p)
{
    p->inp_tap = NULL;
    p->out_tap = NULL;
    p->window_shape = NULL;
    p->fft_buff = NULL;
    p->spectra[0] = NULL;
    p->spectra[1] = NULL;
    p->output = NULL;
    p->energy = NULL;
    pj_fft_init(&p->fft);
    pj_box_init(&p->filter);
    pj_inproc_default(p);
}

void pj_inproc_free(pj_inproc_t *p)
{
    free(p->inp_tap);
    p->inp_tap = NULL;
    free(p->out_tap);
    p->out_tap = NULL;
    free(p->window_shape);
    p->window_shape = NULL;
    free(p->fft_buff);
    p->fft_buff = NULL;
    free(p->spectra[0]);
    p->spectra[0] = NULL;
    free(p->spectra[1]);
    p->spectra[1] = NULL;
    free(p->output);
    p->output = NULL;
    free(p->energy);
    p->energy = NULL;
    pj_fft_free(&p->fft);
    pj_box_free(&p->filter);
}

void pj_inproc_default(pj_inproc_t *p)
{
    p->window_len = 8192;
}

int pj_inproc_preset(pj_inproc_t *p)
{
    double shape_scale;
    size_t idx;

    p->wrap_mask = p->window_len - 1;
    shape_scale = 2.0 / (double)p->window_len;
    free(p->inp_tap);
    p->inp_tap =
        (double *)malloc(p->window_len * sizeof(*p->inp_tap));
    if (p->inp_tap == NULL)
        goto error;
    memset(p->inp_tap, 0, p->window_len * sizeof(*p->inp_tap));
    p->inp_ptr = 0;
    free(p->out_tap);
    p->out_tap =
        (double *)malloc(p->window_len * sizeof(*p->out_tap));
    if (p->out_tap == NULL)
        goto error;
    memset(p->out_tap, 0, p->window_len * sizeof(*p->out_tap));
    p->out_ptr = 0;
    if (pj_fft_preset(&p->fft, p->window_len) < 0)
        goto error;
    free(p->fft_buff);
    p->fft_buff =
        (pj_cmpx_t *)malloc(p->window_len * sizeof(*p->fft_buff));
    if (p->fft_buff == NULL)
        goto error;
    p->slice_separ = p->window_len / 2;
    free(p->window_shape);
    p->window_shape =
        (double *)malloc(p->window_len * sizeof(*p->window_shape));
    if (p->window_shape == NULL)
        goto error;
    for (idx = 0; idx < p->window_len; idx++)
        p->window_shape[idx] =
            shape_scale * sqrt(1.0 - p->fft.twiddle[idx].re);
    p->spectra_len = p->window_len / 2;
    free(p->spectra[0]);
    p->spectra[0] =
        (pj_cmpx_t *)malloc(p->spectra_len * sizeof(*p->spectra[0]));
    free(p->spectra[1]);
    p->spectra[1] =
        (pj_cmpx_t *)malloc(p->spectra_len * sizeof(*p->spectra[1]));
    if (p->spectra[0] == NULL || p->spectra[1] == NULL)
        goto error;
    free(p->output);
    p->output =
        (double *)malloc(p->window_len * sizeof(*p->output));
    if (p->output == NULL)
        goto error;
    memset(p->output, 0, p->window_len * sizeof(*p->output));
    free(p->energy);
    p->energy =
        (double *)malloc(p->spectra_len * sizeof(*p->energy));
    if (p->energy == NULL)
        goto error;
    p->filter.len = p->window_len / 16;
    if (pj_box_preset(&p->filter) < 0)
        goto error;
    return 0;
error:
    pj_inproc_free(p);
    return -1;
}

void pj_inproc_reset(pj_inproc_t *p)
{
    memset(p->inp_tap, 0, p->window_len * sizeof(*p->inp_tap));
    p->inp_ptr = 0;
    memset(p->out_tap, 0, p->window_len * sizeof(*p->out_tap));
    p->out_ptr = 0;
}

static void pj_inproc_limit_spectra(pj_inproc_t *p, pj_cmpx_t *spectra,
    size_t len, double threshold)
{
    size_t max_freq = 3 * (p->spectra_len / 4);
    size_t freq, idx;

    p->filter.len = len;
    pj_box_preset(&p->filter);
    for (freq = 0; freq < len; freq++)
        pj_box_process(&p->filter, p->energy[freq]);
    for (idx = len / 2; freq < max_freq; freq++, idx++) {
        double signal, limit, corr;

        pj_box_process(&p->filter, p->energy[freq]);
        signal = p->energy[idx];
        limit = (p->filter.output / (double)len) * threshold;
        if (signal > limit) {
            corr = sqrt(limit / signal);
            spectra[idx].re *= corr;
            spectra[idx].im *= corr;
            p->energy[idx] = limit;
        }
    }
}

static void pj_inproc_limit_output(pj_inproc_t *p, double threshold)
{
    size_t idx;
    double rms = 0.0;
    double limit;

    for (idx = 0; idx < p->window_len; idx++) {
        double signal = p->output[idx];

        rms += signal * signal;
    }
    rms = sqrt(rms / (double)p->window_len);
    limit = rms * threshold;
    for (idx = 0; idx < p->window_len; idx++) {
        double signal = p->output[idx];

        if (signal > limit)
            p->output[idx] = limit;
        else if (signal < -limit)
            p->output[idx] = -limit;
    }
}

static void pj_inproc_average_energy(pj_inproc_t *p, size_t len)
{
    size_t max_freq = 3 * (p->spectra_len / 4);
    double scale = 1.0 / (double)len;
    size_t half = len / 2;
    size_t idx, freq;

    p->filter.len = len;
    pj_box_preset(&p->filter);
    for (freq = 0; freq < len; freq++)
        pj_box_process(&p->filter, p->energy[freq]);
    for (idx = 0; idx < half; idx++)
        p->energy[idx] = p->filter.output * scale;
    for (; freq < max_freq; freq++, idx++) {
        pj_box_process(&p->filter, p->energy[freq]);
        p->energy[idx] = p->filter.output * scale;
    }
    for (; idx < p->spectra_len; idx++)
        p->energy[idx] = p->filter.output * scale;
}

static void pj_inproc_process_spectra(pj_inproc_t *p, pj_cmpx_t *spectra)
{
    size_t freq;

    for (freq = 0; freq < p->spectra_len; freq++)
        p->energy[freq] =
            spectra[freq].re * spectra[freq].re +
            spectra[freq].im * spectra[freq].im;
    pj_inproc_limit_spectra(p, spectra, p->window_len / 64, 4.0);
    pj_inproc_limit_spectra(p, spectra, p->window_len / 64, 4.0);
    pj_inproc_limit_spectra(p, spectra, p->window_len / 64, 4.0);
    pj_inproc_average_energy(p, p->window_len / 96);
    pj_inproc_average_energy(p, p->window_len / 64);
    for (freq = 0; freq < p->spectra_len; freq++) {
        double corr = p->energy[freq];

        if (corr <= 0.0)
            continue;
        corr = 1.0 / sqrt(corr);
        spectra[freq].re *= corr;
        spectra[freq].im *= corr;
    }
}

int pj_inproc_process(pj_inproc_t *p, const double *in)
{
    size_t idx, time;

    for (idx = 0; idx < p->slice_separ; idx++) {
        p->inp_tap[p->inp_ptr] = in ? in[idx] : 0.0;
        p->inp_ptr += 1;
        p->inp_ptr &= p->wrap_mask;
    }
    for (time = 0; time < p->window_len; time++) {
        p->fft_buff[time].re =
            p->inp_tap[p->inp_ptr] * p->window_shape[time];
        p->inp_ptr += 1;
        p->inp_ptr &= p->wrap_mask;
    }
    for (idx = 0; idx < p->slice_separ; idx++) {
        p->inp_tap[p->inp_ptr] =
            in ? in[idx + p->slice_separ] : 0.0;
        p->inp_ptr += 1;
        p->inp_ptr &= p->wrap_mask;
    }
    for (time = 0; time < p->window_len; time++) {
        p->fft_buff[time].im =
            p->inp_tap[p->inp_ptr] * p->window_shape[time];
        p->inp_ptr += 1;
        p->inp_ptr &= p->wrap_mask;
    }
    pj_fft_process(&p->fft, p->fft_buff);
    pj_fft_separ(&p->fft, p->fft_buff, p->spectra[0], p->spectra[1]);
    pj_inproc_process_spectra(p, p->spectra[0]);
    pj_inproc_process_spectra(p, p->spectra[1]);
    pj_fft_join(&p->fft, p->spectra[0], p->spectra[1], p->fft_buff);
    pj_fft_process(&p->fft, p->fft_buff);
    for (time = 0; time < p->window_len; time++) {
        p->out_tap[p->out_ptr] +=
            p->fft_buff[time].re * p->window_shape[time];
        p->out_ptr += 1;
        p->out_ptr &= p->wrap_mask;
    }
    for (idx = 0; idx < p->slice_separ; idx++) {
        p->output[idx] = p->out_tap[p->out_ptr];
        p->out_tap[p->out_ptr] = 0.0;
        p->out_ptr += 1;
        p->out_ptr &= p->wrap_mask;
    }
    for (time = 0; time < p->window_len; time++) {
        p->out_tap[p->out_ptr] +=
            p->fft_buff[time].im * p->window_shape[time];
        p->out_ptr += 1;
        p->out_ptr &= p->wrap_mask;
    }
    for (idx = 0; idx < p->slice_separ; idx++) {
        p->output[idx + p->slice_separ] = p->out_tap[p->out_ptr];
        p->out_tap[p->out_ptr] = 0.0;
        p->out_ptr += 1;
        p->out_ptr &= p->wrap_mask;
    }
    pj_inproc_limit_output(p, 2.5);
    pj_inproc_limit_output(p, 2.5);
    return (int)p->window_len;
}

#define PJ_STATE_RUNNING 0x0001
#define PJ_STATE_STOPREQ 0x0010

void pj_tx_init(pj_tx_t *t)
{
    pj_fifo8_init(&t->input);
    pj_fecenc_init(&t->encoder);
    pj_mod_init(&t->modulator);
    pj_conv_init(&t->converter);
    t->modulator_output = NULL;
    t->converter_output = NULL;
    t->contestia = 0;
    t->tones = 32;
    t->bandwidth = 1000;
    t->sample_rate = 8000.0;
    t->output_sample_rate = 8000.0;
    t->fcm = 0.0f;
    t->reverse = 0;
    t->bits_per_symbol = 0;
    t->symbols_per_block = 0;
    t->max_output_len = 0;
    t->state = 0;
    t->symbol_ptr = 0;
}

void pj_tx_free(pj_tx_t *t)
{
    pj_fifo8_free(&t->input);
    pj_fecenc_free(&t->encoder);
    pj_mod_free(&t->modulator);
    free(t->modulator_output);
    t->modulator_output = NULL;
    pj_conv_free(&t->converter);
    free(t->converter_output);
    t->converter_output = NULL;
}

int pj_tx_preset(pj_tx_t *t)
{
    if (t->tones < 2)
        t->tones = 2;
    else if (t->tones > 256)
        t->tones = 256;
    if (t->bandwidth < 125)
        t->bandwidth = 125;
    else if (t->bandwidth > 2000)
        t->bandwidth = 2000;
    t->bits_per_symbol = pj_log2((uint32_t)t->tones);
    t->tones = pj_exp2((uint32_t)t->bits_per_symbol);
    t->input.len = 1024;
    if (pj_fifo8_preset(&t->input) < 0)
        goto error;
    t->encoder.contestia = t->contestia;
    t->encoder.bits_per_symbol = t->bits_per_symbol;
    if (pj_fecenc_preset(&t->encoder) < 0)
        goto error;
    t->symbols_per_block = t->encoder.symbols_per_block;
    pj_mod_default(&t->modulator);
    t->modulator.bits_per_symbol = t->bits_per_symbol;
    t->modulator.symbol_len = (size_t)1 <<
        (t->bits_per_symbol + 7 -
            pj_log2((uint32_t)(t->bandwidth / 125)));
    t->bandwidth =
        pj_exp2((uint32_t)pj_log2((uint32_t)(t->bandwidth / 125))) *
        125;
    t->modulator.first_carrier =
        (size_t)(((t->modulator.symbol_len / 16) * t->fcm)) + 1;
    t->modulator.reverse = t->reverse;
    if (pj_mod_preset(&t->modulator) < 0)
        goto error;
    free(t->modulator_output);
    t->modulator_output = (double *)malloc(
        t->modulator.symbol_separ * sizeof(*t->modulator_output));
    if (t->modulator_output == NULL)
        goto error;
    t->converter.output_rate =
        t->output_sample_rate / t->sample_rate;
    if (pj_conv_preset(&t->converter) < 0)
        goto error;
    t->max_output_len = (size_t)ceil(
        (double)t->modulator.symbol_separ * t->output_sample_rate /
            t->sample_rate +
        2.0);
    free(t->converter_output);
    t->converter_output = (double *)malloc(
        t->max_output_len * sizeof(*t->converter_output));
    if (t->converter_output == NULL)
        goto error;
    t->symbol_ptr = 0;
    t->state = 0;
    return 0;
error:
    pj_tx_free(t);
    return -1;
}

void pj_tx_start(pj_tx_t *t)
{
    t->state |= PJ_STATE_RUNNING;
}

void pj_tx_stop(pj_tx_t *t)
{
    t->state |= PJ_STATE_STOPREQ;
}

int pj_tx_running(pj_tx_t *t)
{
    return t->state & PJ_STATE_RUNNING;
}

int pj_tx_postamble(pj_tx_t *t)
{
    return t->state == 0 ? 1 : 0;
}

void pj_tx_putchar(pj_tx_t *t, uint8_t c)
{
    pj_fifo8_write(&t->input, c);
}

size_t pj_tx_ready(pj_tx_t *t)
{
    return pj_fifo8_ready(&t->input);
}

int pj_tx_output(pj_tx_t *t, double *out)
{
    int mod_len, conv_len, idx;
    double maxval = 0.0, temp;

    if (t->symbol_ptr == 0) {
        if ((t->state & PJ_STATE_STOPREQ) &&
            pj_fifo8_empty(&t->input)) {
            t->state = 0;
        } else if (t->state & PJ_STATE_RUNNING) {
            size_t n;

            for (n = 0; n < t->bits_per_symbol; n++) {
                uint8_t code;

                if (pj_fifo8_read(&t->input, &code) <= 0)
                    break;
                t->input_block[n] = code;
            }
            for (; n < t->bits_per_symbol; n++)
                t->input_block[n] = 0;
            pj_fecenc_encode(&t->encoder, t->input_block);
        }
    }
    if (t->state & PJ_STATE_RUNNING) {
        pj_mod_send(&t->modulator,
            t->encoder.output_block[t->symbol_ptr]);
        t->symbol_ptr += 1;
        if (t->symbol_ptr >= t->symbols_per_block)
            t->symbol_ptr = 0;
    }
    mod_len = pj_mod_output(&t->modulator, t->modulator_output);
    conv_len = pj_conv_process(&t->converter, t->modulator_output,
        (size_t)mod_len, t->converter_output);
    if (conv_len < 0)
        return conv_len;
    for (idx = 0; idx < conv_len; idx++) {
        if ((temp = fabs(t->converter_output[idx])) > maxval)
            maxval = temp;
    }
    for (idx = 0; idx < conv_len; idx++)
        out[idx] = t->converter_output[idx] / maxval;
    return conv_len;
}

#define PJ_SLICES_PER_SYMBOL 2

void pj_rx_init(pj_rx_t *r)
{
    pj_conv_init(&r->converter);
    pj_seq_init(&r->input_buffer);
    pj_inproc_init(&r->input_processor);
    pj_demod_init(&r->demodulator);
    pj_softdec_init(&r->ref_decoder);
    r->decoder = NULL;
    pj_syncbuf_init(&r->sync_noise);
    pj_syncbuf_init(&r->sync_signal);
    r->decode_pipe = NULL;
    pj_fifo8_init(&r->output);
    r->contestia = 0;
    r->tones = 32;
    r->bandwidth = 1000;
    r->sync_margin = 8;
    r->sync_integ_len = 4;
    r->sync_threshold = 3.0;
    r->sample_rate = 8000.0;
    r->input_sample_rate = 8000.0;
    r->fcm = 0.0f;
    r->reverse = 0;
    r->bits_per_symbol = 0;
    r->symbols_per_block = 0;
    r->freq_offsets = 0;
    r->block_phases = 0;
    r->block_phase = 0;
    r->sync_weight = 0.0;
    r->sync_best_signal = 0.0;
    r->sync_best_phase = 0;
    r->sync_best_offset = 0;
    r->sync_snr = 0.0;
}

void pj_rx_free(pj_rx_t *r)
{
    size_t idx;

    if (r->decoder != NULL) {
        for (idx = 0;
            idx < PJ_SLICES_PER_SYMBOL * r->freq_offsets; idx++)
            pj_softdec_free(&r->decoder[idx]);
        free(r->decoder);
        r->decoder = NULL;
    }
    if (r->decode_pipe != NULL) {
        for (idx = 0; idx < r->block_phases; idx++)
            pj_pipebuf_free(&r->decode_pipe[idx]);
        free(r->decode_pipe);
        r->decode_pipe = NULL;
    }
    pj_conv_free(&r->converter);
    pj_seq_free(&r->input_buffer);
    pj_inproc_free(&r->input_processor);
    pj_demod_free(&r->demodulator);
    pj_softdec_free(&r->ref_decoder);
    pj_syncbuf_free(&r->sync_signal);
    pj_syncbuf_free(&r->sync_noise);
    pj_fifo8_free(&r->output);
}

int pj_rx_preset(pj_rx_t *r)
{
    size_t idx;

    if (r->tones < 2)
        r->tones = 2;
    else if (r->tones > 256)
        r->tones = 256;
    if (r->bandwidth < 125)
        r->bandwidth = 125;
    else if (r->bandwidth > 2000)
        r->bandwidth = 2000;
    if (r->sync_margin < 2)
        r->sync_margin = 2;
    if (r->sync_integ_len < 2)
        r->sync_integ_len = 2;
    if (r->sync_threshold < 3.0)
        r->sync_threshold = 3.0;
    r->bits_per_symbol = pj_log2((uint32_t)r->tones);
    r->tones = pj_exp2((uint32_t)r->bits_per_symbol);
    r->converter.output_rate =
        r->sample_rate / r->input_sample_rate;
    if (pj_conv_preset(&r->converter) < 0)
        goto error;
    r->demodulator.bits_per_symbol = r->bits_per_symbol;
    r->demodulator.symbol_len = pj_exp2((uint32_t)(r->bits_per_symbol +
        7 - pj_log2((uint32_t)(r->bandwidth / 125))));
    r->bandwidth =
        pj_exp2((uint32_t)pj_log2((uint32_t)(r->bandwidth / 125))) *
        125;
    r->demodulator.first_carrier = (size_t)(
        ((r->demodulator.symbol_len / 16) * r->fcm)) + 1;
    r->demodulator.reverse = r->reverse;
    r->demodulator.decode_margin = r->sync_margin;
    if (pj_demod_preset(&r->demodulator) < 0)
        goto error;
    r->sync_margin = r->demodulator.decode_margin;
    r->input_processor.window_len = 16 * r->demodulator.symbol_len;
    if (pj_inproc_preset(&r->input_processor) < 0)
        goto error;
    pj_softdec_default(&r->ref_decoder);
    r->ref_decoder.bits_per_symbol = r->bits_per_symbol;
    r->ref_decoder.contestia = r->contestia;
    if (pj_softdec_preset(&r->ref_decoder) < 0)
        goto error;
    r->symbols_per_block = r->ref_decoder.symbols_per_block;
    if (r->decoder != NULL) {
        for (idx = 0;
            idx < PJ_SLICES_PER_SYMBOL * r->freq_offsets; idx++)
            pj_softdec_free(&r->decoder[idx]);
    }
    if (r->decode_pipe != NULL) {
        for (idx = 0; idx < r->block_phases; idx++)
            pj_pipebuf_free(&r->decode_pipe[idx]);
    }
    r->freq_offsets = 2 * r->sync_margin + 1;
    r->block_phases = PJ_SLICES_PER_SYMBOL * r->symbols_per_block;
    free(r->decoder);
    r->decoder = (pj_softdec_t *)malloc(
        PJ_SLICES_PER_SYMBOL * r->freq_offsets * sizeof(*r->decoder));
    if (r->decoder == NULL)
        goto error;
    for (idx = 0;
        idx < PJ_SLICES_PER_SYMBOL * r->freq_offsets; idx++) {
        pj_softdec_init(&r->decoder[idx]);
        r->decoder[idx].contestia = r->contestia;
    }
    for (idx = 0;
        idx < PJ_SLICES_PER_SYMBOL * r->freq_offsets; idx++) {
        if (pj_softdec_preset_copy(&r->decoder[idx],
            &r->ref_decoder) < 0)
            goto error;
    }
    free(r->decode_pipe);
    r->decode_pipe = (pj_pipebuf_t *)malloc(
        r->block_phases * sizeof(*r->decode_pipe));
    if (r->decode_pipe == NULL)
        goto error;
    for (idx = 0; idx < r->block_phases; idx++)
        pj_pipebuf_init(&r->decode_pipe[idx]);
    for (idx = 0; idx < r->block_phases; idx++) {
        r->decode_pipe[idx].width = r->freq_offsets;
        r->decode_pipe[idx].len = r->sync_integ_len;
        if (pj_pipebuf_preset(&r->decode_pipe[idx]) < 0)
            goto error;
        pj_pipebuf_clear(&r->decode_pipe[idx]);
    }
    r->sync_signal.width = r->freq_offsets;
    r->sync_signal.len = r->block_phases;
    if (pj_syncbuf_preset(&r->sync_signal) < 0)
        goto error;
    pj_syncbuf_clear(&r->sync_signal);
    r->sync_noise.width = r->freq_offsets;
    r->sync_noise.len = r->block_phases;
    if (pj_syncbuf_preset(&r->sync_noise) < 0)
        goto error;
    pj_syncbuf_clear(&r->sync_noise);
    r->sync_weight = 1.0 / (double)r->sync_integ_len;
    r->block_phase = 0;
    r->sync_best_signal = 0.0;
    r->sync_best_phase = 0;
    r->sync_best_offset = 0;
    r->sync_snr = 0.0;
    if (pj_seq_ensure(&r->input_buffer,
        r->input_processor.window_len + 2048) < 0)
        goto error;
    r->output.len = 1024;
    if (pj_fifo8_preset(&r->output) < 0)
        goto error;
    return 0;
error:
    pj_rx_free(r);
    return -1;
}

void pj_rx_reset(pj_rx_t *r)
{
    size_t idx;

    pj_conv_reset(&r->converter);
    pj_seq_clear(&r->input_buffer);
    pj_inproc_reset(&r->input_processor);
    for (idx = 0;
        idx < PJ_SLICES_PER_SYMBOL * r->freq_offsets; idx++)
        pj_softdec_reset(&r->decoder[idx]);
    for (idx = 0; idx < r->block_phases; idx++)
        pj_pipebuf_clear(&r->decode_pipe[idx]);
    pj_syncbuf_clear(&r->sync_signal);
    pj_syncbuf_clear(&r->sync_noise);
    r->block_phase = 0;
    r->sync_best_signal = 0.0;
    r->sync_best_phase = 0;
    r->sync_best_offset = 0;
    r->sync_snr = 0.0;
    pj_fifo8_reset(&r->output);
}

static void pj_rx_process_symbol(pj_rx_t *r, const double *in)
{
    size_t offset, slice;

    pj_demod_process(&r->demodulator, in);
    for (slice = 0; slice < PJ_SLICES_PER_SYMBOL; slice++) {
        pj_lp3_t *noise_ptr =
            pj_syncbuf_abs(&r->sync_noise, r->block_phase);
        pj_lp3_t *signal_ptr =
            pj_syncbuf_abs(&r->sync_signal, r->block_phase);
        uint64_t *block_ptr =
            pj_pipebuf_curr(&r->decode_pipe[r->block_phase]);
        size_t best_offset = 0;
        double best_signal = 0.0;
        double symbol[8];

        for (offset = 0; offset < r->freq_offsets; offset++) {
            pj_softdec_t *dec = &r->decoder[
                slice * r->freq_offsets + offset];
            double noise, signal;

            pj_demod_softdec(&r->demodulator, symbol, slice,
                (int)offset - (int)(r->freq_offsets / 2));
            pj_softdec_input(dec, symbol);
            pj_softdec_process(dec);
            pj_softdec_output(dec, block_ptr);
            noise = dec->noise_energy;
            pj_lp3_process(noise_ptr, noise, r->sync_weight);
            signal = dec->signal;
            pj_lp3_process(signal_ptr, signal, r->sync_weight);
            signal = signal_ptr->out;
            if (signal > best_signal) {
                best_signal = signal;
                best_offset = offset;
            }
            block_ptr++;
            noise_ptr++;
            signal_ptr++;
        }
        pj_pipebuf_inc(&r->decode_pipe[r->block_phase]);
        if (r->block_phase == r->sync_best_phase) {
            r->sync_best_signal = best_signal;
            r->sync_best_offset = best_offset;
        } else if (best_signal > r->sync_best_signal) {
            r->sync_best_signal = best_signal;
            r->sync_best_phase = r->block_phase;
            r->sync_best_offset = best_offset;
        }
        {
            int dist =
                (int)r->block_phase - (int)r->sync_best_phase;

            if (dist < 0)
                dist += (int)r->block_phases;
            if (dist == (int)(r->block_phases / 2)) {
                double best_noise;

                if (r->block_phase + 1 >= r->sync_noise.len)
                    best_noise = 0.0;
                else
                    best_noise = sqrt(noise_ptr->out);
                if (best_noise == 0.0)
                    r->sync_snr = 0.0;
                else
                    r->sync_snr = r->sync_best_signal / best_noise;
                if (r->sync_snr >= r->sync_threshold) {
                    uint64_t *best_ptr = pj_pipebuf_curr(
                        &r->decode_pipe[r->sync_best_phase]);
                    uint64_t block = best_ptr[r->sync_best_offset];
                    size_t byte;

                    for (byte = 0; byte < r->bits_per_symbol;
                        byte++) {
                        pj_fifo8_write(&r->output,
                            (uint8_t)(block & 0xFFu));
                        block >>= 8;
                    }
                }
                if (r->sync_snr > 100.0)
                    r->sync_snr = 0.0;
            }
        }
        r->block_phase++;
    }
    if (r->block_phase >= r->block_phases)
        r->block_phase -= r->block_phases;
}

static void pj_rx_process_input_buffer(pj_rx_t *r)
{
    while (r->input_buffer.len >= r->input_processor.window_len) {
        size_t idx;

        pj_inproc_process(&r->input_processor, r->input_buffer.elem);
        pj_seq_delete(&r->input_buffer, 0,
            r->input_processor.window_len);
        for (idx = 0; idx < r->input_processor.window_len;
            idx += r->demodulator.symbol_separ)
            pj_rx_process_symbol(r,
                r->input_processor.output + idx);
    }
}

int pj_rx_process(pj_rx_t *r, const double *in, size_t n)
{
    if (pj_conv_process_seq(&r->converter, in, n,
        &r->input_buffer) < 0)
        return -1;
    pj_rx_process_input_buffer(r);
    return 0;
}

void pj_rx_flush(pj_rx_t *r)
{
    size_t idx, flush_len;

    pj_rx_process_input_buffer(r);
    for (idx = r->input_buffer.len;
        idx < r->input_processor.window_len; idx++)
        r->input_buffer.elem[(int)idx] = 0.0;
    r->input_buffer.len = r->input_processor.window_len;
    pj_rx_process_input_buffer(r);
    for (idx = 0; idx < r->input_processor.window_len; idx++)
        r->input_buffer.elem[(int)idx] = 0.0;
    flush_len = r->demodulator.symbol_separ * r->symbols_per_block *
        r->sync_integ_len * 2;
    for (idx = 0; idx < flush_len;
        idx += r->input_processor.window_len) {
        r->input_buffer.len = r->input_processor.window_len;
        pj_rx_process_input_buffer(r);
    }
}

int pj_rx_getchar(pj_rx_t *r, uint8_t *c)
{
    return pj_fifo8_read(&r->output, c);
}
