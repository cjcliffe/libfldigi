/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <fldigi/cw.h>

#include "vectors/cw_meta.inc"
#include "wav.h"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *cw_tx_def;
static int cw_tx_def_n;
static int16_t *cw_tx_alt;
static int cw_tx_alt_n;

#define TEST_TOL 1e-4f

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static int tx_text(fldi_cw_t *m, const char *text, float *out, int cap)
{
    int i, n, total = 0;

    fldi_cw_tx_begin(m);
    for (i = 0; text[i] != '\0'; i++) {
        n = fldi_cw_tx_putc(m, (unsigned char)text[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    if (fldi_cw_tx_end(m) != 0)
        return -1;
    return total;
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

static int rx_audio(fldi_cw_t *m, const int16_t *vec, int n, char *text,
    int cap)
{
    int pos = 0, total = 0, nchars;
    float *chunk = (float *)malloc(511 * sizeof(*chunk));

    if (chunk == NULL)
        return -1;
    while (pos < n) {
        int len = n - pos > 511 ? 511 : n - pos;
        int i;

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        nchars = fldi_cw_rx_feed(m, chunk, len, text + total, cap - total);
        if (nchars < 0) {
            free(chunk);
            return -1;
        }
        total += nchars;
        pos += len;
    }
    free(chunk);
    return total;
}

static void test_config(void)
{
    fldi_cw_config_t cfg;
    fldi_cw_t *m;

    fldi_cw_default_config(&cfg);
    check("cfg-default-wpm", cfg.wpm == 18.0);
    check("cfg-default-bw", cfg.bandwidth_hz == 150.0f);
    check("cfg-default-track", cfg.track == 1);
    check("cfg-default-som", cfg.use_som == 0);

    m = fldi_cw_alloc(NULL);
    check("alloc-default", m != NULL);
    if (m == NULL)
        return;
    check("rx-wpm-init", fldi_cw_receive_wpm(m) == 18);

    {
        fldi_cw_config_t bad = cfg;

        bad.wpm = 4.0;
        check("alloc-bad-wpm", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.wpm = 101.0;
        check("alloc-bad-wpm-hi", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.center_hz = 5000.0f;
        check("alloc-bad-center", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.bandwidth_hz = 0.0f;
        check("alloc-bad-bw", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.dash2dot = 1.0;
        check("alloc-bad-dash", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.attack = 3;
        check("alloc-bad-attack", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.decay = -1;
        check("alloc-bad-decay", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.edge_shape = 2;
        check("alloc-bad-edge", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.prosigns = "short";
        check("alloc-bad-prosigns", fldi_cw_alloc(&bad) == NULL);
        bad = cfg;
        bad.risetime_ms = -1.0;
        check("alloc-bad-rise", fldi_cw_alloc(&bad) == NULL);

        bad = cfg;
        bad.wpm = 4.0;
        check("apply-bad", fldi_cw_apply_config(m, &bad) == -1);
        check("apply-keeps-state", fldi_cw_receive_wpm(m) == 18);
        check("apply-null", fldi_cw_apply_config(m, NULL) == -1);
        check("apply-null-modem", fldi_cw_apply_config(NULL, &cfg) == -1);
    }

    {
        fldi_cw_config_t alt = cfg;

        alt.wpm = 25.0;
        alt.farnsworth_wpm = 12.0;
        alt.use_farnsworth = 1;
        check("apply-alt", fldi_cw_apply_config(m, &alt) == 0);
        check("apply-alt-wpm", fldi_cw_receive_wpm(m) == 25);
    }

    fldi_cw_free(m);
    fldi_cw_free(NULL);
}

static void test_tx(void)
{
    static const char *msg = "VVV Paris CQ Test = 123?";
    fldi_cw_config_t cfg;
    fldi_cw_t *m;
    float *out;
    int cap = 200000, n;

    fldi_cw_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_cw_alloc(&cfg);
    check("tx-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL)
        return;
    n = tx_text(m, msg, out, cap);
    if (n != cw_tx_def_txn)
        printf("tx-def count got %d want %d\n", n, cw_tx_def_txn);
    check("tx-def-count", n == cw_tx_def_txn);
    printf("tx char span: %d (msg %d chars, %d samples)\n",
        fldi_cw_tx_char_span(m), (int)strlen(msg), n);
    check("tx-span",
        n <= fldi_cw_tx_char_span(m) * (int)strlen(msg));
    if (n == cw_tx_def_txn) {
        float worst = max_abs_diff(out, cw_tx_def, n);

        printf("tx-def max diff vs oracle: %g\n", worst);
        check("tx-def-samples", worst < TEST_TOL);
    }

    cfg.wpm = 25.0;
    cfg.farnsworth_wpm = 12.0;
    cfg.use_farnsworth = 1;
    check("tx-alt-apply", fldi_cw_apply_config(m, &cfg) == 0);
    n = tx_text(m, msg, out, cap);
    if (n != cw_tx_alt_txn)
        printf("tx-alt count got %d want %d\n", n, cw_tx_alt_txn);
    check("tx-alt-count", n == cw_tx_alt_txn);
    if (n == cw_tx_alt_txn) {
        float worst = max_abs_diff(out, cw_tx_alt, n);

        printf("tx-alt max diff vs oracle: %g\n", worst);
        check("tx-alt-samples", worst < TEST_TOL);
    }

    fldi_cw_tx_begin(m);
    check("tx-truncated", fldi_cw_tx_putc(m, 'A', out, 10) == -2);
    check("tx-bad-char", fldi_cw_tx_putc(m, 300, out, cap) == -1);
    check("tx-null", fldi_cw_tx_putc(NULL, 'A', out, cap) == -1);
    check("tx-end-null", fldi_cw_tx_end(NULL) == -1);
    /* Unmapped input emits nothing. */
    fldi_cw_tx_begin(m);
    check("tx-unmapped", fldi_cw_tx_putc(m, '\r', out, cap) == 0);

    free(out);
    fldi_cw_free(m);
}

static void test_rx_case(const int16_t *vec, int n, const char *expect,
    const char *tag, int som, double wpm)
{
    fldi_cw_config_t cfg;
    fldi_cw_t *m;
    char text[256];
    int nchars;
    char name[64];

    fldi_cw_default_config(&cfg);
    cfg.use_som = som;
    cfg.wpm = wpm;
    m = fldi_cw_alloc(&cfg);
    if (m == NULL) {
        check(tag, 0);
        return;
    }
    nchars = rx_audio(m, vec, n, text, (int)sizeof(text) - 1);
    snprintf(name, sizeof(name), "%s-count", tag);
    check(name, nchars == (int)strlen(expect));
    if (nchars >= 0 && nchars < (int)sizeof(text)) {
        text[nchars] = '\0';
        snprintf(name, sizeof(name), "%s-text", tag);
        if (nchars != (int)strlen(expect) ||
            memcmp(text, expect, (size_t)nchars) != 0) {
            printf("%s got [%s]\n", tag, text);
            check(name, 0);
        } else {
            check(name, 1);
        }
    } else {
        snprintf(name, sizeof(name), "%s-text", tag);
        check(name, 0);
    }
    fldi_cw_free(m);
}

static void test_rx(void)
{
    static const char *defexp = "TT PARIS CQ TEST <BT> 123? ";
    static const char *altexp =
        "V V P A R I S C Q T E S T <BT> 1 2 3 ? ";

    test_rx_case(cw_tx_def, cw_tx_def_n, defexp, "rx-def-legacy", 0, 18.0);
    test_rx_case(cw_tx_def, cw_tx_def_n, defexp, "rx-def-som", 1, 18.0);
    test_rx_case(cw_tx_alt, cw_tx_alt_n, altexp, "rx-alt-legacy", 0, 25.0);

    {
        fldi_cw_t *m = fldi_cw_alloc(NULL);
        float chunk[64];
        int i;

        check("rx-edge-setup", m != NULL);
        if (m != NULL) {
            for (i = 0; i < 64; i++)
                chunk[i] = 0.0f;
            check("rx-null-samples",
                fldi_cw_rx_feed(m, NULL, 10, (char *)chunk, 4) == -1);
            check("rx-null-modem",
                fldi_cw_rx_feed(NULL, chunk, 10, (char *)chunk, 4) == -1);
            check("rx-max",
                fldi_cw_rx_max_chars(m, cw_tx_def_n) >= 27);
            check("rx-max-null", fldi_cw_rx_max_chars(NULL, 10) == -1);
        }
        fldi_cw_free(m);
    }
}

static void test_loopback(void)
{
    static const char *msg = "VVV QUICK BROWN FOX 456?";
    fldi_cw_t *tx, *rx;
    float *audio;
    char text[256];
    int cap = 300000, n, nchars;

    tx = fldi_cw_alloc(NULL);
    rx = fldi_cw_alloc(NULL);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    check("loop-setup", tx != NULL && rx != NULL && audio != NULL);
    if (tx == NULL || rx == NULL || audio == NULL) {
        free(audio);
        fldi_cw_free(tx);
        fldi_cw_free(rx);
        return;
    }
    n = tx_text(tx, msg, audio, cap);
    check("loop-tx", n > 0 && n < cap - 8000);
    if (n > 0) {
        int i;

        for (i = 0; i < 8000; i++)
            audio[n + i] = 0.0f;
        /* Feed through the float path directly. */
        {
            int pos = 0, total = 0, got = 0;

            n += 8000;
            while (pos < n) {
                int len = n - pos > 511 ? 511 : n - pos;

                got = fldi_cw_rx_feed(rx, audio + pos, len,
                    text + total, (int)sizeof(text) - 1 - total);
                if (got < 0)
                    break;
                total += got;
                pos += len;
            }
            nchars = got < 0 ? -1 : total;
        }
        check("loop-rx", nchars > 0);
        if (nchars > 0 && nchars < (int)sizeof(text)) {
            /* Pinned against the upstream oracle decoding
             * this same port-generated audio. */
            static const char *expect =
                "TT QUICK BROWN FOX 456? ";

            text[nchars] = '\0';
            if (nchars != (int)strlen(expect) ||
                memcmp(text, expect, (size_t)nchars) != 0) {
                printf("loop got [%s]\n", text);
                check("loop-text", 0);
            } else {
                check("loop-text", 1);
            }
        } else {
            check("loop-text", 0);
        }
    }
    free(audio);
    fldi_cw_free(tx);
    fldi_cw_free(rx);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cw_tx_def.wav",
            cw_tx_def_rate, &cw_tx_def, &cw_tx_def_n) != 0) {
        printf("cannot load cw_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cw_tx_alt.wav",
            cw_tx_alt_rate, &cw_tx_alt, &cw_tx_alt_n) != 0) {
        printf("cannot load cw_tx_alt.wav: %s\n",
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
    test_rx();
    test_loopback();
    if (fails == 0)
        printf("cw: all checks passed\n");
    return fails != 0;
}
