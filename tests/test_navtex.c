/* SPDX-License-Identifier: GPL-3.0-or-later */
/* NAVTEX modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/navtex.h>

#include "vectors/navtex_meta.inc"
#include "wav.h"
#include "vectors/navtex_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *navtex_tx_ntx;
static int navtex_tx_ntx_n;
static int16_t *navtex_tx_stx;
static int navtex_tx_stx_n;

static const char nav_msg[] =
    "QUICK BROWN FOX 123\r\nSecond line 456? Yes!\x07\r\n"
    "End 7890.";

static int fails = 0;

static void check(const char *tag, int ok)
{
    if (ok)
        printf("ok %s\n", tag);
    else {
        printf("FAIL %s\n", tag);
        fails++;
    }
}

static void check_tx(const char *tag, fldi_navtex_config_t *cfg,
    const int16_t *vec, int txn)
{
    fldi_navtex_t *m = fldi_navtex_alloc(cfg);
    float *out;
    int total = 0, i, n, ok = 1, msgn = (int)strlen(nav_msg);
    double worst = 0.0;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    n = fldi_navtex_tx_begin_span(m) +
        msgn * fldi_navtex_tx_char_span(m) +
        fldi_navtex_tx_end_span(m);
    out = (float *)malloc(((size_t)n + 16) * sizeof(*out));
    if (out == NULL) {
        check(tag, 0);
        fldi_navtex_free(m);
        return;
    }
    n = fldi_navtex_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_navtex_tx_putc(m,
            (unsigned char)nav_msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_navtex_tx_end(m, out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (total != txn)
        ok = 0;
    if (ok) {
        for (i = 0; i < txn; i++) {
            double d = fabs((double)out[i] -
                (double)vec[i] / 32768.0);

            if (d > worst)
                worst = d;
        }
        if (worst > 1e-4)
            ok = 0;
    }
    if (!ok)
        printf("%s total=%d(%d) worst=%.3g\n", tag, total, txn,
            worst);
    check(tag, ok);
    free(out);
    fldi_navtex_free(m);
}

static int feed_rx(fldi_navtex_t *m, const int16_t *vec, int vn,
    char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_navtex_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    return n;
}

static void check_rx(const char *tag, fldi_navtex_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en)
{
    fldi_navtex_t *m = fldi_navtex_alloc(cfg);
    char got[1024];
    int n, ok = 1;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(got, 0, sizeof(got));
    n = feed_rx(m, vec, vn, got, (int)sizeof(got));
    if (n != en)
        ok = 0;
    if (ok && en > 0 && memcmp(got, expect, (size_t)en) != 0)
        ok = 0;
    if (!ok)
        printf("%s got=%d want=%d\n", tag, n, en);
    check(tag, ok);
    fldi_navtex_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "navtex_tx_ntx.wav",
            navtex_tx_ntx_rate, &navtex_tx_ntx, &navtex_tx_ntx_n) != 0) {
        printf("cannot load navtex_tx_ntx.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "navtex_tx_stx.wav",
            navtex_tx_stx_rate, &navtex_tx_stx, &navtex_tx_stx_n) != 0) {
        printf("cannot load navtex_tx_stx.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    fldi_navtex_config_t cfg, bad;
    fldi_navtex_t *m;

    fldi_navtex_default_config(&cfg);
    check_tx("tx-ntx", &cfg, navtex_tx_ntx, navtex_tx_ntx_n);
    fldi_navtex_default_config(&cfg);
    cfg.variant = FLDI_NAVTEX_SITORB;
    check_tx("tx-stx", &cfg, navtex_tx_stx, navtex_tx_stx_n);

    fldi_navtex_default_config(&cfg);
    check_rx("rx-ntx", &cfg, navtex_tx_ntx, navtex_tx_ntx_n,
        navtex_rx_ntx, navtex_rx_ntx_n);
    fldi_navtex_default_config(&cfg);
    cfg.variant = FLDI_NAVTEX_SITORB;
    check_rx("rx-stx", &cfg, navtex_tx_stx, navtex_tx_stx_n,
        navtex_rx_stx, navtex_rx_stx_n);
    fldi_navtex_default_config(&cfg);
    cfg.variant = FLDI_NAVTEX_SITORB;
    cfg.reverse = 1;
    check_rx("rx-rev", &cfg, navtex_tx_stx, navtex_tx_stx_n,
        navtex_rx_rev, navtex_rx_rev_n);

    fldi_navtex_default_config(&cfg);
    check("default-variant",
        cfg.variant == FLDI_NAVTEX_NAVTEX);
    check("default-center", cfg.center_hz == 1000.0f);
    check("default-txlevel", cfg.txlevel_db == -3.0f);
    check("default-reverse", cfg.reverse == 0);
    check("native-rate",
        fldi_navtex_native_rate(FLDI_NAVTEX_NAVTEX) ==
        11025);
    check("native-rate-stx",
        fldi_navtex_native_rate(FLDI_NAVTEX_SITORB) ==
        11025);
    check("native-rate-bad",
        fldi_navtex_native_rate(
            FLDI_NAVTEX_VARIANT_COUNT) == -1);

    fldi_navtex_default_config(&cfg);
    m = fldi_navtex_alloc(&cfg);
    check("alloc", m != NULL);
    if (m != NULL) {
        float tone[16];
        char text[16];

        check("begin-span",
            fldi_navtex_tx_begin_span(m) ==
            110250 + 28 * 7 * 110);
        check("char-span",
            fldi_navtex_tx_char_span(m) == 2 * 2 * 7 * 110);
        check("end-span",
            fldi_navtex_tx_end_span(m) ==
            36 * 7 * 110 + 22050);
        check("rxmax",
            fldi_navtex_rx_max_chars(m, 11025) >= 69);
        check("rxmax-null",
            fldi_navtex_rx_max_chars(NULL, 8) == -1);
        check("rx-null",
            fldi_navtex_rx_feed(NULL, NULL, 0, NULL,
                0) == -1);
        check("rx-bad",
            fldi_navtex_rx_feed(m, NULL, 8, NULL, 0) == -1);
        check("putc-range",
            fldi_navtex_tx_putc(m, 256, NULL, 0) == -1);
        check("span-null",
            fldi_navtex_tx_begin_span(NULL) == -1);
        check("begin-null",
            fldi_navtex_tx_begin(NULL, NULL, 0) == -1);
        check("end-null",
            fldi_navtex_tx_end(NULL, NULL, 0) == -1);
        check("begin-trunc",
            fldi_navtex_tx_begin(m, tone, 4) == -2);
        fldi_navtex_free(m);
        fldi_navtex_default_config(&cfg);
        m = fldi_navtex_alloc(&cfg);
        check("realloc", m != NULL);
        if (m != NULL) {
            char full[1024];
            int r = feed_rx(m, navtex_tx_ntx,
                navtex_tx_ntx_n, text, 4);

            check("rx-trunc", r == -1);
            fldi_navtex_reset_rx(m);
            memset(full, 0, sizeof(full));
            r = feed_rx(m, navtex_tx_ntx, navtex_tx_ntx_n,
                full, (int)sizeof(full));
            check("rx-reset",
                r == navtex_rx_ntx_n &&
                memcmp(full, navtex_rx_ntx,
                    (size_t)navtex_rx_ntx_n) == 0);
            fldi_navtex_free(m);
        }
    }

    fldi_navtex_default_config(&bad);
    bad.variant = FLDI_NAVTEX_VARIANT_COUNT;
    check("alloc-bad-variant",
        fldi_navtex_alloc(&bad) == NULL);
    fldi_navtex_default_config(&bad);
    bad.center_hz = 5000.0f;
    check("alloc-bad-center",
        fldi_navtex_alloc(&bad) == NULL);
    fldi_navtex_default_config(&bad);
    bad.txlevel_db = (float)INFINITY;
    check("alloc-bad-txlevel",
        fldi_navtex_alloc(&bad) == NULL);
    fldi_navtex_default_config(&cfg);
    m = fldi_navtex_alloc(&cfg);
    check("alloc2", m != NULL);
    if (m != NULL) {
        check("apply-null",
            fldi_navtex_apply_config(m, NULL) == -1);
        check("apply-bad",
            fldi_navtex_apply_config(m, &bad) == -1);
        fldi_navtex_default_config(&cfg);
        cfg.variant = FLDI_NAVTEX_SITORB;
        check("apply-ok",
            fldi_navtex_apply_config(m, &cfg) == 0);
        check("apply-span",
            fldi_navtex_tx_begin_span(m) == 4 * 7 * 110);
        fldi_navtex_free(m);
    }
    fldi_navtex_free(NULL);
    fldi_navtex_default_config(NULL);
    return fails != 0;
}
