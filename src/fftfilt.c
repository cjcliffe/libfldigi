/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/filters/fftfilt.cxx, FLDigi 4.1.23. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/fftfilt.h>
#include <fldigi/fft.h>

#define FLDI_FFTFILT_PI 3.141592653589793f

struct fldi_fftfilt {
    fldi_fft_cc_t *fft;
    fldi_complex_f *filter;
    fldi_complex_f *timedata;
    fldi_complex_f *freqdata;
    fldi_complex_f *ovlbuf;
    fldi_complex_f *output;
    fldi_complex_f *ht;
    int flen;
    int flen2;
    int inptr;
    int pass;
};

static float fsinc(float fc, int i, int len)
{
    if (i == len / 2)
        return 2.0f * fc;
    return sinf(2.0f * FLDI_FFTFILT_PI * fc * (float)(i - len / 2)) /
        (FLDI_FFTFILT_PI * (float)(i - len / 2));
}

static float blackman(int i, int len)
{
    return 0.42f - 0.50f * cosf(2.0f * FLDI_FFTFILT_PI * (float)i / (float)len) +
        0.08f * cosf(4.0f * FLDI_FFTFILT_PI * (float)i / (float)len);
}

static float sinc(float x)
{
    if (fabsf(x) < 1e-10f)
        return 1.0f;
    return sinf(FLDI_FFTFILT_PI * x) / (FLDI_FFTFILT_PI * x);
}

fldi_fftfilt_t *fldi_fftfilt_alloc(int len)
{
    fldi_fftfilt_t *f;

    if (len < 4 || (len & 1) != 0)
        return NULL;
    f = (fldi_fftfilt_t *)malloc(sizeof(*f));
    if (f == NULL)
        return NULL;
    f->fft = fldi_fft_cc_alloc(len);
    f->filter = (fldi_complex_f *)malloc((size_t)len * sizeof(*f->filter));
    f->timedata = (fldi_complex_f *)malloc((size_t)len * sizeof(*f->timedata));
    f->freqdata = (fldi_complex_f *)malloc((size_t)len * sizeof(*f->freqdata));
    f->output = (fldi_complex_f *)malloc((size_t)len * sizeof(*f->output));
    f->ovlbuf =
        (fldi_complex_f *)malloc((size_t)(len / 2) * sizeof(*f->ovlbuf));
    f->ht = (fldi_complex_f *)malloc((size_t)len * sizeof(*f->ht));
    if (f->fft == NULL || f->filter == NULL || f->timedata == NULL ||
        f->freqdata == NULL || f->output == NULL || f->ovlbuf == NULL ||
        f->ht == NULL) {
        fldi_fft_cc_free(f->fft);
        free(f->filter);
        free(f->timedata);
        free(f->freqdata);
        free(f->output);
        free(f->ovlbuf);
        free(f->ht);
        free(f);
        return NULL;
    }
    f->flen = len;
    f->flen2 = len >> 1;
    f->inptr = 0;
    f->pass = 0;
    return f;
}

void fldi_fftfilt_free(fldi_fftfilt_t *f)
{
    if (f == NULL)
        return;
    fldi_fft_cc_free(f->fft);
    free(f->filter);
    free(f->timedata);
    free(f->freqdata);
    free(f->output);
    free(f->ovlbuf);
    free(f->ht);
    free(f);
}

int fldi_fftfilt_size(const fldi_fftfilt_t *f)
{
    return f->flen;
}

static void clear_filter(fldi_fftfilt_t *f)
{
    int i;

    for (i = 0; i < f->flen; i++) {
        f->filter[i].re = 0.0f;
        f->filter[i].im = 0.0f;
        f->timedata[i].re = 0.0f;
        f->timedata[i].im = 0.0f;
        f->freqdata[i].re = 0.0f;
        f->freqdata[i].im = 0.0f;
        f->output[i].re = 0.0f;
        f->output[i].im = 0.0f;
        f->ht[i].re = 0.0f;
        f->ht[i].im = 0.0f;
    }
    for (i = 0; i < f->flen2; i++) {
        f->ovlbuf[i].re = 0.0f;
        f->ovlbuf[i].im = 0.0f;
    }
    f->inptr = 0;
}

void fldi_fftfilt_create_filter(fldi_fftfilt_t *f, float f1, float f2)
{
    int i, lowpass, highpass;
    float scale, mag;

    clear_filter(f);
    for (i = 0; i < f->flen; i++) {
        f->ht[i].re = 0.0f;
        f->ht[i].im = 0.0f;
    }
    lowpass = (f2 != 0.0f);
    highpass = (f1 != 0.0f);
    for (i = 0; i < f->flen2; i++) {
        f->ht[i].re = 0.0f;
        f->ht[i].im = 0.0f;
        if (lowpass)
            f->ht[i].re += fsinc(f2, i, f->flen2);
        if (highpass)
            f->ht[i].re -= fsinc(f1, i, f->flen2);
    }
    if (highpass && f2 < f1)
        f->ht[f->flen2 / 2].re += 1.0f;
    for (i = 0; i < f->flen2; i++) {
        float w = blackman(i, f->flen2);

        f->ht[i].re *= w;
        f->ht[i].im *= w;
    }
    memcpy(f->filter, f->ht, (size_t)f->flen * sizeof(*f->filter));
    /* kissfft is out-of-place only; freqdata is free during design. */
    fldi_fft_cc_forward(f->fft, f->filter, f->freqdata);
    memcpy(f->filter, f->freqdata, (size_t)f->flen * sizeof(*f->filter));
    scale = 0.0f;
    for (i = 0; i < f->flen2; i++) {
        mag = fldi_cabs(f->filter[i]);
        if (mag > scale)
            scale = mag;
    }
    if (scale != 0.0f) {
        for (i = 0; i < f->flen; i++) {
            f->filter[i].re /= scale;
            f->filter[i].im /= scale;
        }
    }
    f->pass = 1;
}

void fldi_fftfilt_create_lpf(fldi_fftfilt_t *f, float fc)
{
    fldi_fftfilt_create_filter(f, 0.0f, fc);
}

void fldi_fftfilt_rtty(fldi_fftfilt_t *f, float fc)
{
    int i;
    float freq = fc * 1.4f;

    for (i = 0; i < f->flen2; i++) {
        float x = (float)i / (float)f->flen2;
        float dht;
        float ang;

        dht = x <= 0.0f ? 1.0f :
            x > 2.0f * freq ? 0.0f :
            cosf((FLDI_FFTFILT_PI * x) / (freq * 4.0f));
        dht *= dht;
        dht /= sinc(2.0f * (float)i * freq);
        ang = (float)i * -0.5f * FLDI_FFTFILT_PI;
        f->filter[i].re = dht * cosf(ang);
        f->filter[i].im = dht * sinf(ang);
        ang = (float)i * 0.5f * FLDI_FFTFILT_PI;
        f->filter[(f->flen - i) % f->flen].re = dht * cosf(ang);
        f->filter[(f->flen - i) % f->flen].im = dht * sinf(ang);
    }
    f->pass = 1;
}

int fldi_fftfilt_run(fldi_fftfilt_t *f, fldi_complex_f in,
    const fldi_complex_f **out)
{
    int i;
    float inv_n;

    f->timedata[f->inptr++] = in;
    if (f->inptr < f->flen2)
        return 0;
    if (f->pass)
        --f->pass;
    /* The unwritten tail of timedata stays zero from the last clear,
     * so transforming it directly matches the upstream full copy. */
    fldi_fft_cc_forward(f->fft, f->timedata, f->output);
    for (i = 0; i < f->flen; i++)
        f->freqdata[i] = fldi_cmul(f->output[i], f->filter[i]);
    /* kissfft leaves the backward transform unscaled; upstream Green
     * FFT normalizes by 1/N, so scale here for the same composite. */
    fldi_fft_cc_backward(f->fft, f->freqdata, f->output);
    inv_n = 1.0f / (float)f->flen;
    for (i = 0; i < f->flen2; i++) {
        fldi_complex_f cur = fldi_cscale(f->output[i], inv_n);
        fldi_complex_f next = fldi_cscale(f->output[i + f->flen2], inv_n);

        f->output[i] = fldi_cadd(f->ovlbuf[i], cur);
        f->ovlbuf[i] = next;
    }
    f->inptr = 0;
    if (f->pass)
        return 0;
    *out = f->output;
    return f->flen2;
}

int fldi_fftfilt_flush_size(const fldi_fftfilt_t *f)
{
    return f->flen - f->inptr;
}
