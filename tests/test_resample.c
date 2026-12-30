/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/fft.h>
#include <fldigi/resample.h>

#define TEST_PI 3.141592653589793f
#define TEST_OUT_RATE 12000
/* 12000 = 2^5 * 3 * 5^3, so a 12000-point FFT gives 1 Hz bins at 12 kHz. */
#define TEST_FFT 12000
#define TEST_REF (6000.0f * 6000.0f)

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static void gen_tone(float *buf, int n, int rate, float freq)
{
    int i;

    for (i = 0; i < n; i++)
        buf[i] = cosf(2.0f * TEST_PI * freq * (float)i / (float)rate);
}

static int run_once(int in_rate, const float *in, int n_in, float *out)
{
    fldi_resample_t *rs = fldi_resample_alloc(in_rate, TEST_OUT_RATE);
    int n_out;

    if (rs == NULL)
        return -1;
    n_out = fldi_resample_process(rs, in, n_in, out,
        fldi_resample_max_out(rs, n_in));
    fldi_resample_free(rs);
    return n_out;
}

int main(void)
{
    fldi_fft_t *fplan;
    fldi_resample_t *rs;
    float *mag2, *in, *out;
    int n_out;

    fplan = fldi_fft_alloc(TEST_FFT);
    mag2 = (float *)malloc((TEST_FFT / 2 + 1) * sizeof(*mag2));
    in = (float *)malloc(96000 * sizeof(*in));
    out = (float *)malloc(25000 * sizeof(*out));
    if (fplan == NULL || mag2 == NULL || in == NULL || out == NULL) {
        printf("FAIL setup: out of memory\n");
        return 1;
    }

    check("alloc-zero", fldi_resample_alloc(0, TEST_OUT_RATE) == NULL);
    check("alloc-neg", fldi_resample_alloc(48000, -1) == NULL);

    rs = fldi_resample_alloc(TEST_OUT_RATE, TEST_OUT_RATE);
    check("alloc", rs != NULL);
    if (rs == NULL)
        return 1;
    /* 1:1 uses a 64-tap prototype, so the delay is 63/2 output samples. */
    check("latency", fldi_resample_latency(rs) == 31.5);
    check("empty", fldi_resample_process(rs, in, 0, out, 10) == 0);
    check("neg-in", fldi_resample_process(rs, in, -1, out, 10) == -1);
    fldi_resample_free(rs);

    rs = fldi_resample_alloc(8000, TEST_OUT_RATE);
    check("alloc-8k", rs != NULL);
    if (rs == NULL)
        return 1;
    /* 192-tap prototype at divide-by-2: 191/2/2 output samples. */
    check("latency-8k", fldi_resample_latency(rs) == 47.75);
    fldi_resample_free(rs);

    gen_tone(in, 96000, 48000, 1000.0f);
    n_out = run_once(48000, in, 96000, out);
    check("48k-count", n_out == 24000);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("48k-level", fabsf(10.0f * log10f(mag2[1000] / TEST_REF)) < 0.2f);

    /* 9 kHz aliases to 3 kHz when decimating to 12 kHz. */
    gen_tone(in, 96000, 48000, 9000.0f);
    n_out = run_once(48000, in, 96000, out);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("48k-alias", 10.0f * log10f(mag2[3000] / TEST_REF) < -50.0f);

    gen_tone(in, 88200, 44100, 1000.0f);
    n_out = run_once(44100, in, 88200, out);
    check("44k-count", n_out == 24000);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("44k-level", fabsf(10.0f * log10f(mag2[1000] / TEST_REF)) < 0.2f);

    /* 10 kHz aliases to 2 kHz when decimating to 12 kHz. */
    gen_tone(in, 88200, 44100, 10000.0f);
    n_out = run_once(44100, in, 88200, out);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("44k-alias", 10.0f * log10f(mag2[2000] / TEST_REF) < -50.0f);

    gen_tone(in, 16000, 8000, 1000.0f);
    n_out = run_once(8000, in, 16000, out);
    check("8k-count", n_out == 24000);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("8k-level", fabsf(10.0f * log10f(mag2[1000] / TEST_REF)) < 0.2f);

    /* The 3 kHz image of interpolation lands at 5 kHz. */
    gen_tone(in, 16000, 8000, 3000.0f);
    n_out = run_once(8000, in, 16000, out);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("8k-image", 10.0f * log10f(mag2[5000] / TEST_REF) < -50.0f);

    gen_tone(in, 24000, 12000, 1000.0f);
    n_out = run_once(12000, in, 24000, out);
    check("1to1-count", n_out == 24000);
    fldi_fft_forward_mag2(fplan, out + n_out - TEST_FFT, mag2);
    check("1to1-level", fabsf(10.0f * log10f(mag2[1000] / TEST_REF)) < 0.1f);

    {
        float *ref_out, *chunk_out;
        int ref_n, chunk_n, o, off;

        /* Awkward prime chunk size exercises stream boundaries. */
        ref_out = (float *)malloc(25000 * sizeof(*ref_out));
        chunk_out = (float *)malloc(25000 * sizeof(*chunk_out));
        if (ref_out == NULL || chunk_out == NULL) {
            printf("FAIL setup: out of memory\n");
            return 1;
        }
        gen_tone(in, 48000, 48000, 1000.0f);
        ref_n = run_once(48000, in, 48000, ref_out);

        rs = fldi_resample_alloc(48000, TEST_OUT_RATE);
        o = 0;
        off = 0;
        while (off < 48000) {
            int piece = 48000 - off > 997 ? 997 : 48000 - off;
            int got = fldi_resample_process(rs, in + off, piece,
                chunk_out + o, fldi_resample_max_out(rs, piece));

            if (got < 0)
                break;
            o += got;
            off += piece;
        }
        chunk_n = o;
        check("chunk-count", chunk_n == ref_n);
        check("chunk-exact", chunk_n == ref_n &&
            memcmp(ref_out, chunk_out, (size_t)ref_n * sizeof(float)) == 0);

        check("short-buffer", fldi_resample_process(rs, in, 48000,
            chunk_out, ref_n - 1) == -1);
        fldi_resample_reset(rs);
        chunk_n = fldi_resample_process(rs, in, 48000, chunk_out,
            fldi_resample_max_out(rs, 48000));
        check("short-clean", chunk_n == ref_n &&
            memcmp(ref_out, chunk_out, (size_t)ref_n * sizeof(float)) == 0);

        fldi_resample_process(rs, in, 24000, chunk_out,
            fldi_resample_max_out(rs, 24000));
        fldi_resample_reset(rs);
        chunk_n = fldi_resample_process(rs, in, 48000, chunk_out,
            fldi_resample_max_out(rs, 48000));
        check("reset", chunk_n == ref_n &&
            memcmp(ref_out, chunk_out, (size_t)ref_n * sizeof(float)) == 0);
        check("max-out-bound", fldi_resample_max_out(rs, 48000) >= ref_n);

        fldi_resample_free(rs);
        free(chunk_out);
        free(ref_out);
    }

    fldi_fft_free(fplan);
    free(out);
    free(in);
    free(mag2);
    if (fails == 0)
        printf("resample: all checks passed\n");
    return fails != 0;
}
