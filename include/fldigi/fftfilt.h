/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/filters/fftfilt.cxx and src/include/fftfilt.h, FLDigi 4.1.23.
 * The FFT engine here is kissfft rather than Green FFT; the composite
 * forward/multiply/inverse scaling matches upstream (inverse is 1/N). */
#ifndef FLDIGI_FFTFILT_H
#define FLDIGI_FFTFILT_H

#include <fldigi/complex.h>

/** Opaque overlap-add FFT convolution filter. */
typedef struct fldi_fftfilt fldi_fftfilt_t;

/** Allocate a filter of length len. len must be even and >= 4.
 *  The filter has no response until a design call runs.
 *  Returns NULL on failure. */
fldi_fftfilt_t *fldi_fftfilt_alloc(int len);

/** Release a filter. NULL-safe. */
void fldi_fftfilt_free(fldi_fftfilt_t *f);

/** Filter length the filter was built for. */
int fldi_fftfilt_size(const fldi_fftfilt_t *f);

/** Design a windowed-sinc filter: f1 < f2 selects bandpass,
 *  f1 > f2 selects band reject, f1 == 0 selects lowpass,
 *  f2 == 0 selects highpass. Frequencies are fractions of the
 *  sample rate. Resets the filter state. */
void fldi_fftfilt_create_filter(fldi_fftfilt_t *f, float f1, float f2);

/** Design a lowpass filter at f times the sample rate.
 *  Resets the filter state. */
void fldi_fftfilt_create_lpf(fldi_fftfilt_t *f, float fc);

/** Design the raised-cosine RTTY baseband filter at f times the
 *  sample rate. Keeps the queued samples, matching upstream. */
void fldi_fftfilt_rtty(fldi_fftfilt_t *f, float fc);

/** Feed one sample. Returns the output block length (half the
 *  filter length) with *out set to the block when a block is
 *  ready, else returns 0. The block stays valid until the next
 *  call on the same filter. Performs no allocation. */
int fldi_fftfilt_run(fldi_fftfilt_t *f, fldi_complex_f in,
    const fldi_complex_f **out);

/** Samples still needed to flush the filter pipeline. */
int fldi_fftfilt_flush_size(const fldi_fftfilt_t *f);

#endif
