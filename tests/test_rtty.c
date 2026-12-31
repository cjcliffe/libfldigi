/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <fldigi/rtty.h>

#include "vectors/rtty_meta.inc"
#include "wav.h"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *rtty_tx_def_shaped;
static int rtty_tx_def_shaped_n;
static int16_t *rtty_tx_def_plain;
static int rtty_tx_def_plain_n;
static int16_t *rtty_tx_alt;
static int rtty_tx_alt_n;

#define TEST_TOL 1e-4f

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

/* Transmit text from a fresh transmission, appending all spans. */
static int tx_text(fldi_rtty_t *m, const char *text, float *out, int cap)
{
    int i, n, total = 0;

    fldi_rtty_tx_begin(m);
    for (i = 0; text[i] != '\0'; i++) {
        n = fldi_rtty_tx_putc(m, (unsigned char)text[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_rtty_tx_end(m, out + total, cap - total);
    if (n < 0)
        return -1;
    return total + n;
}

static float max_abs_diff(const float *a, const int16_t *b, int n)
{
    int i;
    float worst = 0.0f;

    for (i = 0; i < n; i++) {
        float d = fabsf(a[i] - (float)b[i] / 32768.0f);

        if (d > worst)
            worst = d;
    }
    return worst;
}

static void vec_to_float(const int16_t *v, float *f, int n)
{
    int i;

    for (i = 0; i < n; i++)
        f[i] = (float)v[i] / 32768.0f;
}

/* Decode audio fed in odd chunks to prove block-size independence. */
static int rx_audio(fldi_rtty_t *m, const float *audio, int n, char *text,
    int cap)
{
    int pos = 0, total = 0, nchars;

    while (pos < n) {
        int chunk = n - pos > 511 ? 511 : n - pos;

        nchars = fldi_rtty_rx_feed(m, audio + pos, chunk, text + total,
            cap - total);
        if (nchars < 0)
            return -1;
        total += nchars;
        pos += chunk;
    }
    return total;
}

static void test_config(void)
{
    fldi_rtty_config_t cfg;
    fldi_rtty_t *m;

    fldi_rtty_default_config(&cfg);
    check("cfg-default-baud", cfg.baud == 45.0f);
    check("cfg-default-shift", cfg.shift_hz == 170.0f);
    check("cfg-default-stop", cfg.stop_bits == 1.5f);
    check("cfg-default-shaped", cfg.shaped_tx == 1);
    check("cfg-default-afc", cfg.afc_enabled == 1);

    m = fldi_rtty_alloc(NULL);
    check("alloc-default", m != NULL);
    if (m == NULL)
        return;
    check("center-default", fldi_rtty_center(m) == 1500.0f);

    fldi_rtty_set_center(m, 99999.0f);
    check("center-clamp-hi", fldi_rtty_center(m) == 3000.0f - 85.0f);
    fldi_rtty_set_center(m, -5.0f);
    check("center-clamp-lo", fldi_rtty_center(m) == 85.0f);
    fldi_rtty_set_center(m, 1500.0f);

    {
        fldi_rtty_config_t bad = cfg;

        bad.bits = 6;
        check("alloc-bad-bits", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.stop_bits = 1.25f;
        check("alloc-bad-stop", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.parity = (fldi_rtty_parity_t)9;
        check("alloc-bad-parity", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.baud = 10.0f;
        check("alloc-bad-baud-lo", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.baud = 5000.0f;
        check("alloc-bad-baud-hi", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.filter_len = 511;
        check("alloc-bad-filter", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.afc_lo_hz = 3000.0f;
        check("alloc-bad-afc", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.autocrlf_count = 0;
        check("alloc-bad-autocount", fldi_rtty_alloc(&bad) == NULL);
        bad = cfg;
        bad.cwi = 3;
        check("alloc-bad-cwi", fldi_rtty_alloc(&bad) == NULL);

        bad = cfg;
        bad.bits = 6;
        check("apply-bad", fldi_rtty_apply_config(m, &bad) == -1);
        check("apply-keeps-state", fldi_rtty_center(m) == 1500.0f);
        check("apply-null", fldi_rtty_apply_config(m, NULL) == -1);
        check("apply-null-modem",
            fldi_rtty_apply_config(NULL, &cfg) == -1);
    }

    {
        fldi_rtty_config_t alt = cfg;

        alt.baud = 50.0f;
        alt.shift_hz = 425.0f;
        alt.bits = 7;
        alt.parity = FLDI_RTTY_PARITY_EVEN;
        alt.stop_bits = 1.0f;
        check("apply-alt", fldi_rtty_apply_config(m, &alt) == 0);
        check("span-char", fldi_rtty_tx_char_span(m) ==
            (1 + 7 + 1) * (int)(8000.0f / 50.0f + 0.5f) +
            (int)(8000.0f / 50.0f + 0.5f));
    }

    fldi_rtty_free(m);
    fldi_rtty_free(NULL);
}

static void test_tx(void)
{
    static const char *msg = "RYRY 12, TEST!\r\n";
    fldi_rtty_config_t cfg;
    fldi_rtty_t *m;
    float *out;
    int span, n, cap = 100000;

    fldi_rtty_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_rtty_alloc(&cfg);
    check("tx-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL)
        return;

    span = fldi_rtty_tx_begin_span(m) +
        (int)strlen(msg) * fldi_rtty_tx_char_span(m) +
        fldi_rtty_tx_end_span(m);
    check("tx-span-covers", span <= cap);
    n = tx_text(m, msg, out, cap);
    if (n != rtty_tx_def_shaped_n)
        printf("tx-shaped count got %d want %d\n", n,
            rtty_tx_def_shaped_n);
    check("tx-shaped-count", n == rtty_tx_def_shaped_n);
    if (n == rtty_tx_def_shaped_n) {
        float worst = max_abs_diff(out, rtty_tx_def_shaped, n);

        printf("tx-shaped max diff vs oracle: %g\n", worst);
        check("tx-shaped-samples", worst < TEST_TOL);
    }

    cfg.shaped_tx = 0;
    check("tx-plain-apply", fldi_rtty_apply_config(m, &cfg) == 0);
    n = tx_text(m, msg, out, cap);
    if (n != rtty_tx_def_plain_n)
        printf("tx-plain count got %d want %d\n", n,
            rtty_tx_def_plain_n);
    check("tx-plain-count", n == rtty_tx_def_plain_n);
    if (n == rtty_tx_def_plain_n) {
        float worst = max_abs_diff(out, rtty_tx_def_plain, n);

        printf("tx-plain max diff vs oracle: %g\n", worst);
        check("tx-plain-samples", worst < TEST_TOL);
    }

    /* Truncated output reports -2. */
    fldi_rtty_tx_begin(m);
    check("tx-truncated", fldi_rtty_tx_putc(m, 'R', out, 10) == -2);
    check("tx-bad-char", fldi_rtty_tx_putc(m, 300, out, cap) == -1);
    check("tx-null", fldi_rtty_tx_putc(NULL, 'R', out, cap) == -1);

    /* Idle and end spans. */
    {
        int idle, end;

        fldi_rtty_tx_begin(m);
        idle = fldi_rtty_tx_idle(m, out, cap);
        check("tx-idle-span",
            idle <= fldi_rtty_tx_begin_span(m) +
            fldi_rtty_tx_char_span(m));
        end = fldi_rtty_tx_end(m, out, cap);
        check("tx-end-span", end <= fldi_rtty_tx_end_span(m));
        check("tx-idle-end-count", idle > 0 && end > 0);
    }

    free(out);
    fldi_rtty_free(m);
}

static void test_tx_alt(void)
{
    static const char *msg = "Hello 7bit rounded!\n";
    fldi_rtty_config_t cfg;
    fldi_rtty_t *m;
    float *out;
    int cap = 100000, n;

    fldi_rtty_default_config(&cfg);
    cfg.baud = 50.0f;
    cfg.shift_hz = 425.0f;
    cfg.bits = 7;
    cfg.parity = FLDI_RTTY_PARITY_EVEN;
    cfg.stop_bits = 1.0f;
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_rtty_alloc(&cfg);
    check("tx-alt-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL)
        return;
    n = tx_text(m, msg, out, cap);
    if (n != rtty_tx_alt_n)
        printf("tx-alt count got %d want %d\n", n, rtty_tx_alt_n);
    check("tx-alt-count", n == rtty_tx_alt_n);
    if (n == rtty_tx_alt_n) {
        float worst = max_abs_diff(out, rtty_tx_alt, n);

        printf("tx-alt max diff vs oracle: %g\n", worst);
        check("tx-alt-samples", worst < TEST_TOL);
    }
    free(out);
    fldi_rtty_free(m);
}

static void test_rx_case(const int16_t *vec, int n, const char *expect,
    const char *tag, int afc)
{
    fldi_rtty_config_t cfg;
    fldi_rtty_t *m;
    float *audio;
    char text[256];
    int nchars;
    char name[64];

    fldi_rtty_default_config(&cfg);
    audio = (float *)malloc((size_t)n * sizeof(*audio));
    m = fldi_rtty_alloc(&cfg);
    if (audio == NULL || m == NULL) {
        check(tag, 0);
        free(audio);
        fldi_rtty_free(m);
        return;
    }
    fldi_rtty_set_afc(m, afc);
    vec_to_float(vec, audio, n);
    nchars = rx_audio(m, audio, n, text, (int)sizeof(text) - 1);
    snprintf(name, sizeof(name), "%s-count", tag);
    check(name, nchars == (int)strlen(expect));
    if (nchars >= 0 && nchars < (int)sizeof(text)) {
        text[nchars] = '\0';
        snprintf(name, sizeof(name), "%s-text", tag);
        check(name, memcmp(text, expect, (size_t)nchars) == 0 &&
            strlen(expect) == (size_t)nchars);
    } else {
        snprintf(name, sizeof(name), "%s-text", tag);
        check(name, 0);
    }
    snprintf(name, sizeof(name), "%s-center", tag);
    check(name, fabsf(fldi_rtty_center(m) - 1500.0f) < 2.0f);
    free(audio);
    fldi_rtty_free(m);
}

static void test_rx(void)
{
    static const char *expect = "RYRY 12, TEST!\r\n\r\n";

    test_rx_case(rtty_tx_def_shaped, rtty_tx_def_shaped_n, expect,
        "rx-shaped-afc1", 1);
    test_rx_case(rtty_tx_def_shaped, rtty_tx_def_shaped_n, expect,
        "rx-shaped-afc0", 0);
    test_rx_case(rtty_tx_def_plain, rtty_tx_def_plain_n, expect,
        "rx-plain-afc1", 1);

    {
        fldi_rtty_config_t cfg;
        fldi_rtty_t *m;
        float *audio;
        char text[256];
        int nchars;

        fldi_rtty_default_config(&cfg);
        cfg.baud = 50.0f;
        cfg.shift_hz = 425.0f;
        cfg.bits = 7;
        cfg.parity = FLDI_RTTY_PARITY_EVEN;
        cfg.stop_bits = 1.0f;
        audio = (float *)malloc(
            (size_t)rtty_tx_alt_n * sizeof(*audio));
        m = fldi_rtty_alloc(&cfg);
        check("rx-alt-setup", audio != NULL && m != NULL);
        if (audio != NULL && m != NULL) {
            static const char *altexp = "Hello 7bit rounded!\n\r\n";

            vec_to_float(rtty_tx_alt, audio, rtty_tx_alt_n);
            nchars = rx_audio(m, audio, rtty_tx_alt_n, text,
                (int)sizeof(text) - 1);
            check("rx-alt-count", nchars == (int)strlen(altexp));
            if (nchars >= 0 && nchars < (int)sizeof(text)) {
                text[nchars] = '\0';
                check("rx-alt-text",
                    memcmp(text, altexp, (size_t)nchars) == 0 &&
                    strlen(altexp) == (size_t)nchars);
            } else {
                check("rx-alt-text", 0);
            }
        }
        free(audio);
        fldi_rtty_free(m);
    }

    /* Truncated and invalid calls. */
    {
        fldi_rtty_config_t cfg;
        fldi_rtty_t *m;
        float *audio;
        char text[4];

        fldi_rtty_default_config(&cfg);
        audio = (float *)malloc(
            (size_t)rtty_tx_def_shaped_n * sizeof(*audio));
        m = fldi_rtty_alloc(&cfg);
        if (audio != NULL && m != NULL) {
            vec_to_float(rtty_tx_def_shaped, audio, rtty_tx_def_shaped_n);
            check("rx-truncated",
                fldi_rtty_rx_feed(m, audio, rtty_tx_def_shaped_n, text,
                    4) == -2);
            check("rx-null-samples",
                fldi_rtty_rx_feed(m, NULL, 10, text, 4) == -1);
            check("rx-null-modem",
                fldi_rtty_rx_feed(NULL, audio, 10, text, 4) == -1);
            check("rx-max",
                fldi_rtty_rx_max_chars(m, rtty_tx_def_shaped_n) >= 18);
        } else {
            check("rx-edge-setup", 0);
        }
        free(audio);
        fldi_rtty_free(m);
    }
}

static void test_loopback(void)
{
    static const char *msg =
        "THE QUICK BROWN FOX JUMPS OVER 123 LAZY DOGS! "
        "PACK MY BOX WITH FIVE DOZEN LIQUOR JUGS 456, 789. "
        "RYRYRY TESTING 1, 2, 3.\r\n";
    fldi_rtty_t *tx, *rx;
    float *audio;
    char text[512];
    int cap = 400000, n, nchars;

    tx = fldi_rtty_alloc(NULL);
    rx = fldi_rtty_alloc(NULL);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    check("loop-setup", tx != NULL && rx != NULL && audio != NULL);
    if (tx == NULL || rx == NULL || audio == NULL) {
        free(audio);
        fldi_rtty_free(tx);
        fldi_rtty_free(rx);
        return;
    }
    n = tx_text(tx, msg, audio, cap);
    check("loop-tx", n > 0);
    nchars = rx_audio(rx, audio, n, text, (int)sizeof(text) - 1);
    check("loop-rx", nchars > 0);
    if (nchars > 0 && nchars < (int)sizeof(text)) {
        /* Pinned against the upstream oracle decoding this same
         * port-generated audio. */
        static const char *expect =
            "THE QUICK BROWN FOX JUMPS OVER 123 LAZY DOGS! "
            "PACK MY BOX WITH FIVE\r\n"
            "DOZEN LIQUOR JUGS 456, 789. RYRYRY TESTING 1, 2, 3.\r\n"
            "\r\n";

        text[nchars] = '\0';
        if (nchars != (int)strlen(expect) ||
            memcmp(text, expect, (size_t)nchars) != 0) {
            printf("loop got %d chars: [%s]\n", nchars, text);
            check("loop-text", 0);
        } else {
            check("loop-text", 1);
        }
    } else {
        check("loop-text", 0);
    }
    free(audio);
    fldi_rtty_free(tx);
    fldi_rtty_free(rx);
}

static void test_reverse(void)
{
    static const char *msg = "RYRY 12, TEST!\r\n";
    fldi_rtty_config_t cfg;
    fldi_rtty_t *tx, *rx;
    float *audio;
    char text[64];
    int cap = 40000, n, nchars;

    fldi_rtty_default_config(&cfg);
    cfg.reverse = 1;
    tx = fldi_rtty_alloc(&cfg);
    rx = fldi_rtty_alloc(&cfg);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    check("rev-setup", tx != NULL && rx != NULL && audio != NULL);
    if (tx == NULL || rx == NULL || audio == NULL) {
        free(audio);
        fldi_rtty_free(tx);
        fldi_rtty_free(rx);
        return;
    }
    n = tx_text(tx, msg, audio, cap);
    nchars = n > 0 ? rx_audio(rx, audio, n, text, (int)sizeof(text) - 1) : -1;
    check("rev-text", nchars == (int)strlen(msg) + 2);
    if (nchars >= 0 && nchars < (int)sizeof(text)) {
        static const char *expect = "RYRY 12, TEST!\r\n\r\n";

        text[nchars] = '\0';
        check("rev-match", nchars == (int)strlen(expect) &&
            memcmp(text, expect, (size_t)nchars) == 0);
    }
    free(audio);
    fldi_rtty_free(tx);
    fldi_rtty_free(rx);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "rtty_tx_def_shaped.wav",
            rtty_tx_def_shaped_rate, &rtty_tx_def_shaped, &rtty_tx_def_shaped_n) != 0) {
        printf("cannot load rtty_tx_def_shaped.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "rtty_tx_def_plain.wav",
            rtty_tx_def_plain_rate, &rtty_tx_def_plain, &rtty_tx_def_plain_n) != 0) {
        printf("cannot load rtty_tx_def_plain.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "rtty_tx_alt.wav",
            rtty_tx_alt_rate, &rtty_tx_alt, &rtty_tx_alt_n) != 0) {
        printf("cannot load rtty_tx_alt.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    test_config();
    test_tx();
    test_tx_alt();
    test_rx();
    test_loopback();
    test_reverse();
    if (fails == 0)
        printf("rtty: all checks passed\n");
    return fails != 0;
}
