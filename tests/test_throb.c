/* SPDX-License-Identifier: GPL-3.0-or-later */
/* THROB modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/throb.h>

#include "vectors/throb_meta.inc"
#include "wav.h"
#include "vectors/throb_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *throb_tx_def;
static int throb_tx_def_n;
static int16_t *throb_tx_x;
static int throb_tx_x_n;
static int16_t *throb_tx_rev;
static int throb_tx_rev_n;
static int16_t *throb_tx_idle;
static int throb_tx_idle_n;
static int16_t *throb_tx_t1;
static int throb_tx_t1_n;
static int16_t *throb_tx_t2;
static int throb_tx_t2_n;
static int16_t *throb_tx_t4;
static int throb_tx_t4_n;
static int16_t *throb_tx_x1;
static int throb_tx_x1_n;
static int16_t *throb_tx_x2;
static int throb_tx_x2_n;
static int16_t *throb_tx_x4;
static int throb_tx_x4_n;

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

static void check_tx(const char *tag, fldi_throb_config_t *cfg,
    const unsigned char *msg, int msgn, int nodata,
    const int16_t *vec, int txn)
{
    fldi_throb_t *m = fldi_throb_alloc(cfg);
    float *out;
    int total = 0, i, n, ok = 1;
    double worst = 0.0;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    out = (float *)malloc(((size_t)txn + 16) * sizeof(*out));
    if (out == NULL) {
        check(tag, 0);
        fldi_throb_free(m);
        return;
    }
    n = fldi_throb_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_throb_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    for (i = 0; ok && i < nodata; i++) {
        n = fldi_throb_tx_idle(m, out + total, txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_throb_tx_end(m, out + total, txn + 16 - total);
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
    fldi_throb_free(m);
}

static int contains(const char *got, int n, const char *want,
    int wn)
{
    int i;

    if (wn > n)
        return 0;
    for (i = 0; i + wn <= n; i++) {
        if (memcmp(got + i, want, (size_t)wn) == 0)
            return 1;
    }
    return 0;
}

static void check_rx(const char *tag, fldi_throb_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en, int pre, const char *substr, int lo, int hi)
{
    fldi_throb_t *m = fldi_throb_alloc(cfg);
    char got[1024];
    int n = 0, pos = 0, ok = 1;
    float blk[512];

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(got, 0, sizeof(got));
    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_throb_rx_feed(m, blk, len, got + n,
            (int)sizeof(got) - n);
        if (r < 0) {
            ok = 0;
            break;
        }
        n += r;
        pos += len;
    }
    if (n < lo || n > hi)
        ok = 0;
    if (pre > en)
        ok = 0;
    if (ok && pre > 0 && (n < pre ||
        memcmp(got, expect, (size_t)pre) != 0))
        ok = 0;
    if (ok && substr != NULL && !contains(got, n, substr,
            (int)strlen(substr)))
        ok = 0;
    if (!ok) {
        int j;

        printf("%s got %d want [%d,%d] pre %d\n", tag, n, lo,
            hi, pre);
        printf("%s bytes:", tag);
        for (j = 0; j < n && j < 48; j++)
            printf(" %02x",
                (unsigned char)got[j]);
        printf("\n");
    }
    check(tag, ok);
    fldi_throb_free(m);
}

static void test_defaults_rates(void)
{
    fldi_throb_config_t cfg;
    int v, ok = 1;

    fldi_throb_default_config(&cfg);
    check("def-defaults",
        cfg.variant == FLDI_THROB_T4 &&
        cfg.center_hz == 1500.0f &&
        cfg.reverse == 0 &&
        cfg.txlevel_db == -3.0f &&
        cfg.rx_lowercase == 0 &&
        cfg.squelch_on == 0 &&
        cfg.squelch_level == 5.0 &&
        cfg.afc_on == 1);
    for (v = 0; v < FLDI_THROB_VARIANT_COUNT; v++) {
        if (fldi_throb_native_rate((fldi_throb_variant_t)v) !=
            8000)
            ok = 0;
    }
    check("def-rates", ok &&
        fldi_throb_native_rate((fldi_throb_variant_t)-1) == -1 &&
        fldi_throb_native_rate(FLDI_THROB_VARIANT_COUNT) == -1);
    check("def-alloc-null", fldi_throb_alloc(NULL) != NULL);
    {
        fldi_throb_t *m = fldi_throb_alloc(NULL);

        fldi_throb_free(m);
    }
    fldi_throb_free(NULL);
}

static void test_errors(void)
{
    fldi_throb_config_t cfg;
    fldi_throb_t *m;
    float fbuf[16];
    char cbuf[16];

    fldi_throb_default_config(&cfg);
    m = fldi_throb_alloc(&cfg);
    cfg.variant = FLDI_THROB_VARIANT_COUNT;
    check("err-alloc-bad", fldi_throb_alloc(&cfg) == NULL);
    check("err-rx-args",
        fldi_throb_rx_feed(NULL, fbuf, 4, cbuf, 16) == -1 &&
        fldi_throb_rx_feed(m, NULL, 4, cbuf, 16) == -1 &&
        fldi_throb_rx_feed(m, fbuf, -1, cbuf, 16) == -1 &&
        fldi_throb_rx_feed(m, fbuf, 4, NULL, 16) == -1 &&
        fldi_throb_rx_feed(m, fbuf, 4, cbuf, -1) == -1 &&
        fldi_throb_rx_max_chars(NULL, 4) == -1 &&
        fldi_throb_rx_max_chars(m, -1) == -1);
    check("err-tx-args",
        fldi_throb_tx_begin(NULL, fbuf, 16) == -1 &&
        fldi_throb_tx_begin(m, NULL, 16) == -1 &&
        fldi_throb_tx_begin(m, fbuf, -1) == -1 &&
        fldi_throb_tx_putc(NULL, 65, fbuf, 16) == -1 &&
        fldi_throb_tx_putc(m, -1, fbuf, 16) == -1 &&
        fldi_throb_tx_putc(m, 256, fbuf, 16) == -1 &&
        fldi_throb_tx_putc(m, 65, NULL, 16) == -1 &&
        fldi_throb_tx_putc(m, 65, fbuf, -1) == -1 &&
        fldi_throb_tx_idle(NULL, fbuf, 16) == -1 &&
        fldi_throb_tx_idle(m, NULL, 16) == -1 &&
        fldi_throb_tx_idle(m, fbuf, -1) == -1 &&
        fldi_throb_tx_end(NULL, fbuf, 16) == -1 &&
        fldi_throb_tx_end(m, NULL, 16) == -1 &&
        fldi_throb_tx_end(m, fbuf, -1) == -1 &&
        fldi_throb_tx_begin_span(NULL) == -1 &&
        fldi_throb_tx_char_span(NULL) == -1 &&
        fldi_throb_tx_idle_span(NULL) == -1 &&
        fldi_throb_tx_end_span(NULL) == -1);
    check("err-trunc",
        fldi_throb_tx_begin(m, fbuf, 4) == -2 &&
        fldi_throb_tx_putc(m, 65, fbuf, 4) == -2 &&
        fldi_throb_tx_idle(m, fbuf, 4) == -2 &&
        fldi_throb_tx_end(m, fbuf, 4) == -2);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_VARIANT_COUNT;
    check("err-apply", fldi_throb_apply_config(m, &cfg) == -1 &&
        fldi_throb_apply_config(NULL, &cfg) == -1 &&
        fldi_throb_apply_config(m, NULL) == -1);
    check("err-center",
        fldi_throb_apply_config(m,
            &(fldi_throb_config_t){ FLDI_THROB_T4, -1.0f, 0,
                -3.0f, 0, 0, 5.0, 1 }) == -1);
    fldi_throb_reset_rx(NULL);
    fldi_throb_free(m);
}

static const unsigned char throb_msg[] = "QUICK BROWN FOX 123?";
static const unsigned char throb_msg_a[] = "A";

static void test_tx(void)
{
    fldi_throb_config_t cfg;

    fldi_throb_default_config(&cfg);
    check_tx("tx-def", &cfg, throb_msg,
        (int)sizeof(throb_msg) - 1, 0, throb_tx_def,
        throb_tx_def_txn);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_TX4;
    check_tx("tx-x", &cfg, throb_msg,
        (int)sizeof(throb_msg) - 1, 0, throb_tx_x,
        throb_tx_x_txn);
    fldi_throb_default_config(&cfg);
    cfg.reverse = 1;
    check_tx("tx-rev", &cfg, throb_msg,
        (int)sizeof(throb_msg) - 1, 0, throb_tx_rev,
        throb_tx_rev_txn);
    fldi_throb_default_config(&cfg);
    check_tx("tx-idle", &cfg, throb_msg_a,
        (int)sizeof(throb_msg_a) - 1, 2, throb_tx_idle,
        throb_tx_idle_txn);
}

static void test_rx(void)
{
    fldi_throb_config_t cfg;

    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    check_rx("rx-def", &cfg, throb_tx_def, throb_tx_def_n,
        throb_rx_def, throb_rx_def_n, throb_rx_def_pre,
        "QUICK", 34, 34);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_TX4;
    cfg.afc_on = 0;
    check_rx("rx-x", &cfg, throb_tx_x, throb_tx_x_n,
        throb_rx_x, throb_rx_x_n, throb_rx_x_pre,
        "QUICK", 25, 25);
    fldi_throb_default_config(&cfg);
    cfg.reverse = 1;
    cfg.afc_on = 0;
    check_rx("rx-rev", &cfg, throb_tx_rev, throb_tx_rev_n,
        throb_rx_rev, throb_rx_rev_n, throb_rx_rev_pre,
        "QUICK", 34, 34);
    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    check_rx("rx-idle", &cfg, throb_tx_idle, throb_tx_idle_n,
        throb_rx_idle, throb_rx_idle_n, throb_rx_idle_pre,
        "A", 17, 17);
    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    cfg.squelch_on = 1;
    cfg.squelch_level = 1e30;
    check_rx("rx-sql", &cfg, throb_tx_def, throb_tx_def_n,
        throb_rx_sql, throb_rx_sql_n, throb_rx_sql_pre,
        NULL, 0, 0);
    fldi_throb_default_config(&cfg);
    check_rx("rx-afc", &cfg, throb_tx_def, throb_tx_def_n,
        throb_rx_afc, throb_rx_afc_n, throb_rx_afc_pre,
        "QUICK", 32, 34);
    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    cfg.rx_lowercase = 1;
    check_rx("rx-lower", &cfg, throb_tx_def, throb_tx_def_n,
        throb_rx_lower, throb_rx_lower_n, throb_rx_lower_pre,
        "quick", 34, 34);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_T1;
    cfg.afc_on = 0;
    check_rx("rx-t1", &cfg, throb_tx_t1, throb_tx_t1_n,
        throb_rx_t1, throb_rx_t1_n, throb_rx_t1_pre,
        "E", 10, 10);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_T2;
    cfg.afc_on = 0;
    check_rx("rx-t2", &cfg, throb_tx_t2, throb_tx_t2_n,
        throb_rx_t2, throb_rx_t2_n, throb_rx_t2_pre,
        "E", 12, 12);
    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    check_rx("rx-t4", &cfg, throb_tx_t4, throb_tx_t4_n,
        throb_rx_t4, throb_rx_t4_n, throb_rx_t4_pre,
        "E", 15, 15);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_TX1;
    cfg.afc_on = 0;
    check_rx("rx-x1", &cfg, throb_tx_x1, throb_tx_x1_n,
        throb_rx_x1, throb_rx_x1_n, throb_rx_x1_pre,
        "E", 2, 2);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_TX2;
    cfg.afc_on = 0;
    check_rx("rx-x2", &cfg, throb_tx_x2, throb_tx_x2_n,
        throb_rx_x2, throb_rx_x2_n, throb_rx_x2_pre,
        "E", 2, 3);
    fldi_throb_default_config(&cfg);
    cfg.variant = FLDI_THROB_TX4;
    cfg.afc_on = 0;
    check_rx("rx-x4", &cfg, throb_tx_x4, throb_tx_x4_n,
        throb_rx_x4, throb_rx_x4_n, throb_rx_x4_pre,
        "E", 7, 8);
}

static void test_loopback_one(const char *tag,
    fldi_throb_variant_t variant, int txn, int pad)
{
    fldi_throb_config_t cfg;
    fldi_throb_t *tx, *rx;
    float *audio;
    char text[256];
    int total = 0, n, ntext = 0, pos = 0, ok = 1, i;

    fldi_throb_default_config(&cfg);
    cfg.variant = variant;
    cfg.afc_on = 0;
    tx = fldi_throb_alloc(&cfg);
    rx = fldi_throb_alloc(&cfg);
    audio = (float *)malloc(
        ((size_t)txn + (size_t)pad) * sizeof(*audio));
    if (tx == NULL || rx == NULL || audio == NULL) {
        check(tag, 0);
        free(audio);
        fldi_throb_free(tx);
        fldi_throb_free(rx);
        return;
    }
    n = fldi_throb_tx_begin(tx, audio + total, txn - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    if (ok) {
        n = fldi_throb_tx_putc(tx, 'E', audio + total,
            txn - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_throb_tx_end(tx, audio + total, txn - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (total != txn)
        ok = 0;
    for (i = 0; ok && i < pad; i++)
        audio[total + i] = 0.0f;
    memset(text, 0, sizeof(text));
    while (ok && pos < total + pad) {
        int len = total + pad - pos > 512 ?
            512 : total + pad - pos;
        int got = fldi_throb_rx_feed(rx, audio + pos, len,
            text + ntext, (int)sizeof(text) - ntext);

        if (got < 0) {
            ok = 0;
            break;
        }
        ntext += got;
        pos += len;
    }
    if (ok && (ntext < 1 || ntext > 40 ||
        !contains(text, ntext, "E", 1)))
        ok = 0;
    if (!ok)
        printf("%s tx=%d(%d) rx=%d\n", tag, total, txn, ntext);
    check(tag, ok);
    free(audio);
    fldi_throb_free(tx);
    fldi_throb_free(rx);
}

static void test_loopback(void)
{
    test_loopback_one("lb-t1", FLDI_THROB_T1, 49152, 32768);
    test_loopback_one("lb-t2", FLDI_THROB_T2, 24576, 24576);
    test_loopback_one("lb-t4", FLDI_THROB_T4, 12288, 20480);
    test_loopback_one("lb-x1", FLDI_THROB_TX1, 49152, 32768);
    test_loopback_one("lb-x2", FLDI_THROB_TX2, 24576, 24576);
    test_loopback_one("lb-x4", FLDI_THROB_TX4, 12288, 20480);
}

static void test_spans(void)
{
    fldi_throb_config_t cfg;
    int v, ok = 1;

    for (v = 0; v < FLDI_THROB_VARIANT_COUNT; v++) {
        static const unsigned char spanbytes[8] =
            { 'A', 'e', ' ', '?', '@', '-', '\r', '\n' };
        fldi_throb_t *m;
        int bspan, cspan, ispan, espan, i, n, total = 0;
        float *out;
        int cap;

        fldi_throb_default_config(&cfg);
        cfg.variant = (fldi_throb_variant_t)v;
        m = fldi_throb_alloc(&cfg);
        if (m == NULL) {
            ok = 0;
            continue;
        }
        bspan = fldi_throb_tx_begin_span(m);
        cspan = fldi_throb_tx_char_span(m);
        ispan = fldi_throb_tx_idle_span(m);
        espan = fldi_throb_tx_end_span(m);
        if (bspan <= 0 || cspan <= 0 || ispan <= 0 ||
            espan <= 0) {
            ok = 0;
            fldi_throb_free(m);
            continue;
        }
        cap = bspan + 8 * cspan + 2 * ispan + espan;
        out = (float *)malloc((size_t)cap * sizeof(*out));
        if (out == NULL) {
            ok = 0;
            fldi_throb_free(m);
            continue;
        }
        n = fldi_throb_tx_begin(m, out + total, cap - total);
        if (n < 0 || n > bspan)
            ok = 0;
        else
            total += n;
        for (i = 0; i < 8 && ok; i++) {
            n = fldi_throb_tx_putc(m, spanbytes[i],
                out + total, cap - total);
            if (n < 0 || n > cspan)
                ok = 0;
            else
                total += n;
        }
        for (i = 0; i < 2 && ok; i++) {
            n = fldi_throb_tx_idle(m, out + total, cap - total);
            if (n < 0 || n > ispan)
                ok = 0;
            else
                total += n;
        }
        n = fldi_throb_tx_end(m, out + total, cap - total);
        if (n < 0 || n > espan || total + n > cap)
            ok = 0;
        if (fldi_throb_rx_max_chars(m, 8000) != 8000 / 32 + 300)
            ok = 0;
        free(out);
        fldi_throb_free(m);
    }
    check("span-all", ok);
}

static int feed_rx(fldi_throb_t *m, const int16_t *vec, int vn,
    char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_throb_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    return n;
}

static void test_reset_apply(void)
{
    fldi_throb_config_t cfg, alt;
    fldi_throb_t *m;
    char t1[1024], t2[1024];
    int n1, n2;

    fldi_throb_default_config(&cfg);
    cfg.afc_on = 0;
    m = fldi_throb_alloc(&cfg);
    if (m == NULL) {
        check("reset-apply-setup", 0);
        return;
    }
    memset(t1, 0, sizeof(t1));
    memset(t2, 0, sizeof(t2));
    n1 = feed_rx(m, throb_tx_def, throb_tx_def_n, t1,
        (int)sizeof(t1));
    fldi_throb_reset_rx(m);
    n2 = feed_rx(m, throb_tx_def, throb_tx_def_n, t2,
        (int)sizeof(t2));
    check("reset-determinism", n1 == n2 && n1 == 34 &&
        memcmp(t1, t2, (size_t)n1) == 0);
    fldi_throb_default_config(&alt);
    alt.variant = FLDI_THROB_TX4;
    alt.afc_on = 0;
    check("apply-ok", fldi_throb_apply_config(m, &alt) == 0);
    memset(t1, 0, sizeof(t1));
    n1 = feed_rx(m, throb_tx_x, throb_tx_x_n, t1,
        (int)sizeof(t1));
    check("apply-rx", n1 == 25 &&
        memcmp(t1, throb_rx_x, (size_t)throb_rx_x_pre) == 0 &&
        contains(t1, n1, "QUICK", 5));
    fldi_throb_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_def.wav",
            throb_tx_def_rate, &throb_tx_def, &throb_tx_def_n) != 0) {
        printf("cannot load throb_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_x.wav",
            throb_tx_x_rate, &throb_tx_x, &throb_tx_x_n) != 0) {
        printf("cannot load throb_tx_x.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_rev.wav",
            throb_tx_rev_rate, &throb_tx_rev, &throb_tx_rev_n) != 0) {
        printf("cannot load throb_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_idle.wav",
            throb_tx_idle_rate, &throb_tx_idle, &throb_tx_idle_n) != 0) {
        printf("cannot load throb_tx_idle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_t1.wav",
            throb_tx_t1_rate, &throb_tx_t1, &throb_tx_t1_n) != 0) {
        printf("cannot load throb_tx_t1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_t2.wav",
            throb_tx_t2_rate, &throb_tx_t2, &throb_tx_t2_n) != 0) {
        printf("cannot load throb_tx_t2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_t4.wav",
            throb_tx_t4_rate, &throb_tx_t4, &throb_tx_t4_n) != 0) {
        printf("cannot load throb_tx_t4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_x1.wav",
            throb_tx_x1_rate, &throb_tx_x1, &throb_tx_x1_n) != 0) {
        printf("cannot load throb_tx_x1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_x2.wav",
            throb_tx_x2_rate, &throb_tx_x2, &throb_tx_x2_n) != 0) {
        printf("cannot load throb_tx_x2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "throb_tx_x4.wav",
            throb_tx_x4_rate, &throb_tx_x4, &throb_tx_x4_n) != 0) {
        printf("cannot load throb_tx_x4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    test_defaults_rates();
    test_errors();
    test_tx();
    test_rx();
    test_loopback();
    test_spans();
    test_reset_apply();
    if (fails == 0)
        printf("throb: all ok\n");
    else
        printf("throb: %d FAILURES\n", fails);
    return fails != 0;
}
