/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FLDIGI_COMPLEX_H
#define FLDIGI_COMPLEX_H

#include <math.h>

/** Single-precision complex value. Header-defined because MSVC C mode
 *  provides no <complex.h>. Layout matches kiss_fft_cpx. */
typedef struct {
    float re;
    float im;
} fldi_complex_f;

/** Component-wise addition. */
static inline fldi_complex_f fldi_cadd(fldi_complex_f a, fldi_complex_f b)
{
    fldi_complex_f c = { a.re + b.re, a.im + b.im };
    return c;
}

/** Component-wise subtraction. */
static inline fldi_complex_f fldi_csub(fldi_complex_f a, fldi_complex_f b)
{
    fldi_complex_f c = { a.re - b.re, a.im - b.im };
    return c;
}

/** Complex multiplication. */
static inline fldi_complex_f fldi_cmul(fldi_complex_f a, fldi_complex_f b)
{
    fldi_complex_f c =
        { a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re };
    return c;
}

/** Complex conjugate. */
static inline fldi_complex_f fldi_cconj(fldi_complex_f a)
{
    fldi_complex_f c = { a.re, -a.im };
    return c;
}

/** Scale by a real factor. */
static inline fldi_complex_f fldi_cscale(fldi_complex_f a, float s)
{
    fldi_complex_f c = { a.re * s, a.im * s };
    return c;
}

/** Squared magnitude. */
static inline float fldi_cabs2(fldi_complex_f a)
{
    return a.re * a.re + a.im * a.im;
}

/** Magnitude. */
static inline float fldi_cabs(fldi_complex_f a)
{
    return sqrtf(fldi_cabs2(a));
}

#endif
