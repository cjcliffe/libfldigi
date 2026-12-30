/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FLDIGI_WINDOW_H
#define FLDIGI_WINDOW_H

/** Fill w with an n-point Hann window. */
void fldi_window_hann(float *w, int n);

/** Fill w with an n-point Hamming window. */
void fldi_window_hamming(float *w, int n);

/** Fill w with an n-point Nuttal window. */
void fldi_window_nuttal(float *w, int n);

/** Multiply x by w in place, n points. */
void fldi_window_apply(const float *w, float *x, int n);

#endif
