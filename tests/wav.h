/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FLDIGI_WAV_H
#define FLDIGI_WAV_H

/* Test support: minimal WAV reader/writer for reference vectors.
 * Not part of the libfldigi public API. */
#include <stdint.h>

typedef struct {
    int rate;
    int channels;
    int bits;
    int samples;
} wav_info_t;

/** Read a WAV file to mono float samples in [-1, 1]. Handles PCM
 *  8/16/24/32-bit and 32-bit float, any channel count (averaged to
 *  mono), unknown chunks, and WAVE_FORMAT_EXTENSIBLE. *samples is
 *  malloc'd (NULL when the file holds no frames); the caller frees
 *  it. Returns 0 on success, -1 on failure; see wav_last_error(). */
int wav_read_mono(const char *path, float **samples, wav_info_t *info);

/** Read a mono 16-bit PCM WAV file to exact int16 samples.
 *  *samples is malloc'd (NULL when the file holds no frames);
 *  the caller frees it. Returns 0 on success, -1 on failure;
 *  see wav_last_error(). */
int wav_read_s16(const char *path, int16_t **samples,
    wav_info_t *info);

/** Load a reference vector by file name from a directory,
 *  verifying its sample rate. *samples is malloc'd; the caller
 *  frees it. Returns 0 on success, -1 on failure; see
 *  wav_last_error(). */
int wav_load_s16(const char *dir, const char *name, int rate,
    int16_t **samples, int *count);

/** Write mono float samples as 16-bit PCM. Clamps out-of-range input.
 *  Returns 0 on success, -1 on failure; see wav_last_error(). */
int wav_write_mono16(const char *path, const float *samples, int count,
    int rate);

/** Human-readable reason for the last failure. */
const char *wav_last_error(void);

#endif
