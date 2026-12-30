/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FLDIGI_FFT_H
#define FLDIGI_FFT_H

#include <fldigi/complex.h>

/** Opaque real-input forward FFT plan. */
typedef struct fldi_fft fldi_fft_t;

/** Smallest even transform length >= n with only 2/3/5 factors.
 *  Minimum result is 2. */
int fldi_fft_next_fast_size(int n);

/** Allocate a plan for nfft real samples. nfft must be even and >= 2.
 *  Returns NULL on failure. */
fldi_fft_t *fldi_fft_alloc(int nfft);

/** Release a plan. NULL-safe. */
void fldi_fft_free(fldi_fft_t *plan);

/** Transform length the plan was built for. */
int fldi_fft_size(const fldi_fft_t *plan);

/** Forward transform: nfft real samples in, nfft/2+1 complex bins out.
 *  Unscaled. Performs no allocation. */
void fldi_fft_forward(const fldi_fft_t *plan, const float *in,
    fldi_complex_f *out);

/** Forward transform to magnitude-squared spectrum, nfft/2+1 bins.
 *  Unscaled. Performs no allocation. */
void fldi_fft_forward_mag2(const fldi_fft_t *plan, const float *in,
    float *mag2);

/** Backward transform: nfft/2+1 complex bins in, nfft real
 *  samples out. Unscaled. In and out must not overlap.
 *  Performs no allocation. */
void fldi_fft_backward(const fldi_fft_t *plan,
    const fldi_complex_f *in, float *out);

/** Opaque complex forward/backward FFT plan. */
typedef struct fldi_fft_cc fldi_fft_cc_t;

/** Allocate a complex plan for n points. n must be >= 1.
 *  Returns NULL on failure. */
fldi_fft_cc_t *fldi_fft_cc_alloc(int n);

/** Release a complex plan. NULL-safe. */
void fldi_fft_cc_free(fldi_fft_cc_t *plan);

/** Transform length the complex plan was built for. */
int fldi_fft_cc_size(const fldi_fft_cc_t *plan);

/** Complex forward transform, n points. Unscaled. In and out
 *  must not overlap. Performs no allocation. */
void fldi_fft_cc_forward(const fldi_fft_cc_t *plan,
    const fldi_complex_f *in, fldi_complex_f *out);

/** Complex backward transform, n points. Unscaled. In and out
 *  must not overlap. Performs no allocation. */
void fldi_fft_cc_backward(const fldi_fft_cc_t *plan,
    const fldi_complex_f *in, fldi_complex_f *out);

#endif
