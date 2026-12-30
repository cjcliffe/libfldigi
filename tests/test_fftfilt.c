/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <fldigi/fftfilt.h>

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static fldi_complex_f cx(float re, float im)
{
    fldi_complex_f c = { re, im };

    return c;
}

int main(void)
{
    fldi_fftfilt_t *f;
    const fldi_complex_f *out;
    int i, n, got;

    check("alloc-odd", fldi_fftfilt_alloc(511) == NULL);
    check("alloc-small", fldi_fftfilt_alloc(2) == NULL);
    f = fldi_fftfilt_alloc(512);
    check("alloc", f != NULL);
    if (f == NULL)
        return 1;
    check("size", fldi_fftfilt_size(f) == 512);
    check("flush-fresh", fldi_fftfilt_flush_size(f) == 512);

    fldi_fftfilt_create_lpf(f, 0.1f);
    got = 0;
    for (i = 0; i < 255; i++) {
        n = fldi_fftfilt_run(f, cx(1.0f, 0.0f), &out);
        if (n != 0)
            got++;
    }
    check("run-cadence-quiet", got == 0);
    check("flush-mid", fldi_fftfilt_flush_size(f) == 512 - 255);
    n = fldi_fftfilt_run(f, cx(1.0f, 0.0f), &out);
    check("run-cadence-block", n == 256);
    check("flush-block", fldi_fftfilt_flush_size(f) == 512);

    /* Unity-gain lowpass passes DC after settling. */
    for (i = 0; i < 256 * 8; i++)
        n = fldi_fftfilt_run(f, cx(1.0f, 0.0f), &out);
    check("dc-block", n == 256);
    {
        float re = 0.0f, im = 0.0f;

        for (i = 0; i < 256; i++) {
            re += out[i].re;
            im += out[i].im;
        }
        re /= 256.0f;
        im /= 256.0f;
        check("dc-gain", fabsf(re - 1.0f) < 1e-3f && fabsf(im) < 1e-3f);
    }

    /* The same filter rejects a Nyquist-rate alternating input. */
    for (i = 0; i < 256 * 8; i++) {
        float v = (i & 1) ? -1.0f : 1.0f;

        n = fldi_fftfilt_run(f, cx(v, 0.0f), &out);
    }
    {
        float peak = 0.0f;

        for (i = 0; i < 256; i++) {
            float m = fldi_cabs(out[i]);

            if (m > peak)
                peak = m;
        }
        check("nyquist-reject", peak < 0.05f);
    }

    /* Bandpass between 0.1 and 0.2 passes a mid-band tone. */
    fldi_fftfilt_create_filter(f, 0.1f, 0.2f);
    for (i = 0; i < 256 * 8; i++) {
        float ph = 2.0f * 3.141592653589793f * 0.15f * (float)i;

        n = fldi_fftfilt_run(f, cx(cosf(ph), sinf(ph)), &out);
    }
    {
        float mean = 0.0f;

        for (i = 0; i < 256; i++)
            mean += fldi_cabs(out[i]);
        mean /= 256.0f;
        check("bp-gain", fabsf(mean - 1.0f) < 0.05f);
    }

    /* RTTY baseband design runs and stays bounded on noise. */
    {
        fldi_fftfilt_t *g = fldi_fftfilt_alloc(512);
        unsigned seed = 12345;
        int finite = 1;

        check("rtty-alloc", g != NULL);
        if (g == NULL)
            return 1;
        fldi_fftfilt_create_lpf(g, 45.0f / 8000.0f);
        fldi_fftfilt_rtty(g, 45.0f / 8000.0f);
        for (i = 0; i < 256 * 6; i++) {
            float v;

            seed = seed * 1103515245u + 12345u;
            v = (float)((seed >> 16) & 0xFFFFu) / 32768.0f - 1.0f;
            n = fldi_fftfilt_run(g, cx(v, v), &out);
            if (n != 0) {
                int k;

                for (k = 0; k < n; k++) {
                    if (!isfinite(out[k].re) || !isfinite(out[k].im) ||
                        fldi_cabs(out[k]) > 4.0f)
                        finite = 0;
                }
            }
        }
        check("rtty-bounded", finite);
        fldi_fftfilt_free(g);
    }

    fldi_fftfilt_free(f);
    fldi_fftfilt_free(NULL);

    if (fails == 0)
        printf("fftfilt: all checks passed\n");
    return fails != 0;
}
