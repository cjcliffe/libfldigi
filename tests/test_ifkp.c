/* SPDX-License-Identifier: GPL-3.0-or-later */
/* IFKP modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/ifkp.h>

#include "vectors/ifkp_meta.inc"
#include "wav.h"
#include "vectors/ifkp_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *ifkp_tx_def;
static int ifkp_tx_def_n;
static int16_t *ifkp_tx_b0;
static int ifkp_tx_b0_n;
static int16_t *ifkp_tx_b2;
static int ifkp_tx_b2_n;
static int16_t *ifkp_tx_mix;
static int ifkp_tx_mix_n;
static int16_t *ifkp_tx_idle;
static int ifkp_tx_idle_n;
static int16_t *ifkp_tx_m0;
static int ifkp_tx_m0_n;
static int16_t *ifkp_tx_m1;
static int ifkp_tx_m1_n;
static int16_t *ifkp_tx_m2;
static int ifkp_tx_m2_n;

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

static void check_tx(const char *tag, fldi_ifkp_config_t *cfg,
    const unsigned char *msg, int msgn, int nodata,
    const int16_t *vec, int txn)
{
    fldi_ifkp_t *m = fldi_ifkp_alloc(cfg);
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
        fldi_ifkp_free(m);
        return;
    }
    n = fldi_ifkp_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_ifkp_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    for (i = 0; ok && i < nodata; i++) {
        n = fldi_ifkp_tx_idle(m, out + total, txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_ifkp_tx_end(m, out + total, txn + 16 - total);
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
    fldi_ifkp_free(m);
}

static int feed_rx(fldi_ifkp_t *m, const int16_t *vec, int vn,
    char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_ifkp_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    return n;
}

static void check_rx(const char *tag, fldi_ifkp_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en)
{
    fldi_ifkp_t *m = fldi_ifkp_alloc(cfg);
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
    if (!ok) {
        int j;

        printf("%s got %d want %d\n", tag, n, en);
        printf("%s bytes:", tag);
        for (j = 0; j < n && j < 48; j++)
            printf(" %02x", (unsigned char)got[j]);
        printf("\n");
    }
    check(tag, ok);
    fldi_ifkp_free(m);
}

static void test_defaults_rates(void)
{
    fldi_ifkp_config_t cfg;
    int v, ok = 1;

    fldi_ifkp_default_config(&cfg);
    check("def-defaults",
        cfg.variant == FLDI_IFKP_BAUD10 &&
        cfg.center_hz == 1500.0f &&
        cfg.txlevel_db == -3.0f &&
        cfg.squelch_on == 0 &&
        cfg.squelch_level == 5.0);
    for (v = 0; v < FLDI_IFKP_VARIANT_COUNT; v++) {
        if (fldi_ifkp_native_rate((fldi_ifkp_variant_t)v) !=
            16000)
            ok = 0;
    }
    check("def-rates", ok &&
        fldi_ifkp_native_rate((fldi_ifkp_variant_t)-1) == -1 &&
        fldi_ifkp_native_rate(FLDI_IFKP_VARIANT_COUNT) == -1);
    check("def-alloc-null", fldi_ifkp_alloc(NULL) != NULL);
    {
        fldi_ifkp_t *m = fldi_ifkp_alloc(NULL);

        fldi_ifkp_free(m);
    }
    fldi_ifkp_free(NULL);
}

static void test_errors(void)
{
    fldi_ifkp_config_t cfg;
    fldi_ifkp_t *m;
    float fbuf[16];
    char cbuf[16];

    fldi_ifkp_default_config(&cfg);
    m = fldi_ifkp_alloc(&cfg);
    cfg.variant = FLDI_IFKP_VARIANT_COUNT;
    check("err-alloc-bad", fldi_ifkp_alloc(&cfg) == NULL);
    check("err-rx-args",
        fldi_ifkp_rx_feed(NULL, fbuf, 4, cbuf, 16) == -1 &&
        fldi_ifkp_rx_feed(m, NULL, 4, cbuf, 16) == -1 &&
        fldi_ifkp_rx_feed(m, fbuf, -1, cbuf, 16) == -1 &&
        fldi_ifkp_rx_feed(m, fbuf, 4, NULL, 16) == -1 &&
        fldi_ifkp_rx_feed(m, fbuf, 4, cbuf, -1) == -1 &&
        fldi_ifkp_rx_max_chars(NULL, 4) == -1 &&
        fldi_ifkp_rx_max_chars(m, -1) == -1);
    check("err-tx-args",
        fldi_ifkp_tx_begin(NULL, fbuf, 16) == -1 &&
        fldi_ifkp_tx_begin(m, NULL, 16) == -1 &&
        fldi_ifkp_tx_begin(m, fbuf, -1) == -1 &&
        fldi_ifkp_tx_putc(NULL, 65, fbuf, 16) == -1 &&
        fldi_ifkp_tx_putc(m, -1, fbuf, 16) == -1 &&
        fldi_ifkp_tx_putc(m, 256, fbuf, 16) == -1 &&
        fldi_ifkp_tx_putc(m, 65, NULL, 16) == -1 &&
        fldi_ifkp_tx_putc(m, 65, fbuf, -1) == -1 &&
        fldi_ifkp_tx_idle(NULL, fbuf, 16) == -1 &&
        fldi_ifkp_tx_idle(m, NULL, 16) == -1 &&
        fldi_ifkp_tx_idle(m, fbuf, -1) == -1 &&
        fldi_ifkp_tx_end(NULL, fbuf, 16) == -1 &&
        fldi_ifkp_tx_end(m, NULL, 16) == -1 &&
        fldi_ifkp_tx_end(m, fbuf, -1) == -1 &&
        fldi_ifkp_tx_begin_span(NULL) == -1 &&
        fldi_ifkp_tx_char_span(NULL) == -1 &&
        fldi_ifkp_tx_idle_span(NULL) == -1 &&
        fldi_ifkp_tx_end_span(NULL) == -1);
    check("err-trunc",
        fldi_ifkp_tx_begin(m, fbuf, 4) == -2 &&
        fldi_ifkp_tx_putc(m, 65, fbuf, 4) == -2 &&
        fldi_ifkp_tx_idle(m, fbuf, 4) == -2 &&
        fldi_ifkp_tx_end(m, fbuf, 4) == -2);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_VARIANT_COUNT;
    check("err-apply", fldi_ifkp_apply_config(m, &cfg) == -1 &&
        fldi_ifkp_apply_config(NULL, &cfg) == -1 &&
        fldi_ifkp_apply_config(m, NULL) == -1);
    check("err-center",
        fldi_ifkp_apply_config(m,
            &(fldi_ifkp_config_t){ FLDI_IFKP_BAUD10, -1.0f,
                -3.0f, 0, 5.0 }) == -1);
    fldi_ifkp_reset_rx(NULL);
    fldi_ifkp_free(m);
}

static const unsigned char ifkp_msg[] = "QUICK BROWN FOX 123?";
static const unsigned char ifkp_msg_mix[] = "The Quick Brown 123?";
static const unsigned char ifkp_msg_a[] = "A";
static const unsigned char ifkp_msg_e[] = "E";

static void test_tx(void)
{
    fldi_ifkp_config_t cfg;

    fldi_ifkp_default_config(&cfg);
    check_tx("tx-def", &cfg, ifkp_msg,
        (int)sizeof(ifkp_msg) - 1, 0, ifkp_tx_def,
        ifkp_tx_def_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD05;
    check_tx("tx-b0", &cfg, ifkp_msg,
        (int)sizeof(ifkp_msg) - 1, 0, ifkp_tx_b0,
        ifkp_tx_b0_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD20;
    check_tx("tx-b2", &cfg, ifkp_msg,
        (int)sizeof(ifkp_msg) - 1, 0, ifkp_tx_b2,
        ifkp_tx_b2_n);
    fldi_ifkp_default_config(&cfg);
    check_tx("tx-mix", &cfg, ifkp_msg_mix,
        (int)sizeof(ifkp_msg_mix) - 1, 0, ifkp_tx_mix,
        ifkp_tx_mix_n);
    fldi_ifkp_default_config(&cfg);
    check_tx("tx-idle", &cfg, ifkp_msg_a,
        (int)sizeof(ifkp_msg_a) - 1, 2, ifkp_tx_idle,
        ifkp_tx_idle_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD05;
    check_tx("tx-m0", &cfg, ifkp_msg_e,
        (int)sizeof(ifkp_msg_e) - 1, 0, ifkp_tx_m0,
        ifkp_tx_m0_n);
    fldi_ifkp_default_config(&cfg);
    check_tx("tx-m1", &cfg, ifkp_msg_e,
        (int)sizeof(ifkp_msg_e) - 1, 0, ifkp_tx_m1,
        ifkp_tx_m1_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD20;
    check_tx("tx-m2", &cfg, ifkp_msg_e,
        (int)sizeof(ifkp_msg_e) - 1, 0, ifkp_tx_m2,
        ifkp_tx_m2_n);
}

static void test_rx(void)
{
    fldi_ifkp_config_t cfg;

    fldi_ifkp_default_config(&cfg);
    check_rx("rx-def", &cfg, ifkp_tx_def, ifkp_tx_def_n,
        ifkp_rx_def, ifkp_rx_def_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD05;
    check_rx("rx-b0", &cfg, ifkp_tx_b0, ifkp_tx_b0_n,
        ifkp_rx_b0, ifkp_rx_b0_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD20;
    check_rx("rx-b2", &cfg, ifkp_tx_b2, ifkp_tx_b2_n,
        ifkp_rx_b2, ifkp_rx_b2_n);
    fldi_ifkp_default_config(&cfg);
    check_rx("rx-mix", &cfg, ifkp_tx_mix, ifkp_tx_mix_n,
        ifkp_rx_mix, ifkp_rx_mix_n);
    fldi_ifkp_default_config(&cfg);
    check_rx("rx-idle", &cfg, ifkp_tx_idle, ifkp_tx_idle_n,
        ifkp_rx_idle, ifkp_rx_idle_n);
    fldi_ifkp_default_config(&cfg);
    cfg.squelch_on = 1;
    cfg.squelch_level = 101.0;
    check_rx("rx-sql", &cfg, ifkp_tx_def, ifkp_tx_def_n,
        ifkp_rx_sql, ifkp_rx_sql_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD05;
    check_rx("rx-m0", &cfg, ifkp_tx_m0, ifkp_tx_m0_n,
        ifkp_rx_m0, ifkp_rx_m0_n);
    fldi_ifkp_default_config(&cfg);
    check_rx("rx-m1", &cfg, ifkp_tx_m1, ifkp_tx_m1_n,
        ifkp_rx_m1, ifkp_rx_m1_n);
    fldi_ifkp_default_config(&cfg);
    cfg.variant = FLDI_IFKP_BAUD20;
    check_rx("rx-m2", &cfg, ifkp_tx_m2, ifkp_tx_m2_n,
        ifkp_rx_m2, ifkp_rx_m2_n);
}

static void test_spans(void)
{
    fldi_ifkp_config_t cfg;
    int v, ok = 1;

    for (v = 0; v < FLDI_IFKP_VARIANT_COUNT; v++) {
        static const unsigned char spanbytes[8] =
            { 'A', 'e', ' ', '?', 0x01, 0xff, 0x00, '\n' };
        fldi_ifkp_t *m;
        int bspan, cspan, ispan, espan, i, n, total = 0;
        float *out;
        int cap;

        fldi_ifkp_default_config(&cfg);
        cfg.variant = (fldi_ifkp_variant_t)v;
        m = fldi_ifkp_alloc(&cfg);
        if (m == NULL) {
            ok = 0;
            continue;
        }
        bspan = fldi_ifkp_tx_begin_span(m);
        cspan = fldi_ifkp_tx_char_span(m);
        ispan = fldi_ifkp_tx_idle_span(m);
        espan = fldi_ifkp_tx_end_span(m);
        if (bspan <= 0 || cspan <= 0 || ispan <= 0 ||
            espan <= 0) {
            ok = 0;
            fldi_ifkp_free(m);
            continue;
        }
        cap = bspan + 8 * cspan + 2 * ispan + espan;
        out = (float *)malloc((size_t)cap * sizeof(*out));
        if (out == NULL) {
            ok = 0;
            fldi_ifkp_free(m);
            continue;
        }
        n = fldi_ifkp_tx_begin(m, out + total, cap - total);
        if (n < 0 || n > bspan)
            ok = 0;
        else
            total += n;
        for (i = 0; i < 8 && ok; i++) {
            n = fldi_ifkp_tx_putc(m, spanbytes[i],
                out + total, cap - total);
            if (n < 0 || n > cspan)
                ok = 0;
            else
                total += n;
        }
        for (i = 0; i < 2 && ok; i++) {
            n = fldi_ifkp_tx_idle(m, out + total, cap - total);
            if (n < 0 || n > ispan)
                ok = 0;
            else
                total += n;
        }
        n = fldi_ifkp_tx_end(m, out + total, cap - total);
        if (n < 0 || n > espan || total + n > cap)
            ok = 0;
        if (fldi_ifkp_rx_max_chars(m, 16000) != 16000 / 256 + 16)
            ok = 0;
        free(out);
        fldi_ifkp_free(m);
    }
    check("span-all", ok);
}

static void test_reset_apply(void)
{
    fldi_ifkp_config_t cfg, alt;
    fldi_ifkp_t *m;
    char t1[1024], t2[1024];
    int n1, n2;

    fldi_ifkp_default_config(&cfg);
    m = fldi_ifkp_alloc(&cfg);
    if (m == NULL) {
        check("reset-apply-setup", 0);
        return;
    }
    memset(t1, 0, sizeof(t1));
    memset(t2, 0, sizeof(t2));
    n1 = feed_rx(m, ifkp_tx_def, ifkp_tx_def_n, t1,
        (int)sizeof(t1));
    fldi_ifkp_reset_rx(m);
    n2 = feed_rx(m, ifkp_tx_def, ifkp_tx_def_n, t2,
        (int)sizeof(t2));
    check("reset-determinism", n1 == n2 && n1 == 20 &&
        memcmp(t1, t2, (size_t)n1) == 0);
    fldi_ifkp_default_config(&alt);
    alt.variant = FLDI_IFKP_BAUD05;
    check("apply-ok", fldi_ifkp_apply_config(m, &alt) == 0);
    memset(t1, 0, sizeof(t1));
    n1 = feed_rx(m, ifkp_tx_b0, ifkp_tx_b0_n, t1,
        (int)sizeof(t1));
    check("apply-rx", n1 == ifkp_rx_b0_n &&
        memcmp(t1, ifkp_rx_b0, (size_t)n1) == 0);
    fldi_ifkp_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_def.wav",
            ifkp_tx_def_rate, &ifkp_tx_def, &ifkp_tx_def_n) != 0) {
        printf("cannot load ifkp_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_b0.wav",
            ifkp_tx_b0_rate, &ifkp_tx_b0, &ifkp_tx_b0_n) != 0) {
        printf("cannot load ifkp_tx_b0.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_b2.wav",
            ifkp_tx_b2_rate, &ifkp_tx_b2, &ifkp_tx_b2_n) != 0) {
        printf("cannot load ifkp_tx_b2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_mix.wav",
            ifkp_tx_mix_rate, &ifkp_tx_mix, &ifkp_tx_mix_n) != 0) {
        printf("cannot load ifkp_tx_mix.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_idle.wav",
            ifkp_tx_idle_rate, &ifkp_tx_idle, &ifkp_tx_idle_n) != 0) {
        printf("cannot load ifkp_tx_idle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_m0.wav",
            ifkp_tx_m0_rate, &ifkp_tx_m0, &ifkp_tx_m0_n) != 0) {
        printf("cannot load ifkp_tx_m0.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_m1.wav",
            ifkp_tx_m1_rate, &ifkp_tx_m1, &ifkp_tx_m1_n) != 0) {
        printf("cannot load ifkp_tx_m1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "ifkp_tx_m2.wav",
            ifkp_tx_m2_rate, &ifkp_tx_m2, &ifkp_tx_m2_n) != 0) {
        printf("cannot load ifkp_tx_m2.wav: %s\n",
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
    test_spans();
    test_reset_apply();
    if (fails == 0)
        printf("ifkp: all ok\n");
    else
        printf("ifkp: %d FAILURES\n", fails);
    return fails != 0;
}
