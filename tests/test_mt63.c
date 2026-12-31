/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MT63 modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/mt63.h>

#include "vectors/mt63_meta.inc"
#include "wav.h"
#include "vectors/mt63_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *mt63_tx_500s;
static int mt63_tx_500s_n;
static int16_t *mt63_tx_500l;
static int mt63_tx_500l_n;
static int16_t *mt63_tx_1000s;
static int mt63_tx_1000s_n;
static int16_t *mt63_tx_1000l;
static int mt63_tx_1000l_n;
static int16_t *mt63_tx_2000s;
static int mt63_tx_2000s_n;
static int16_t *mt63_tx_2000l;
static int mt63_tx_2000l_n;
static int16_t *mt63_tx_8bit;
static int mt63_tx_8bit_n;
static int16_t *mt63_tx_empty;
static int mt63_tx_empty_n;

static const unsigned char mt_msg[] =
    "MT63 QUICK BROWN FOX 123\nSECOND LINE 456? YES!\nEND 7890.";
static const unsigned char mt_8bit[] =
    { 0x41, 0x01, 0x80, 0xc9, 0xff, 0x5a };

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

static void check_tx(const char *tag, fldi_mt63_config_t *cfg,
    const unsigned char *msg, int msgn, const int16_t *vec,
    int txn)
{
    fldi_mt63_t *m = fldi_mt63_alloc(cfg);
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
        fldi_mt63_free(m);
        return;
    }
    n = fldi_mt63_tx_begin(m, out, txn + 16);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_mt63_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_mt63_tx_end(m, out + total,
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
    fldi_mt63_free(m);
}

static int feed_rx(fldi_mt63_t *m, const int16_t *vec, int vn,
    char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[1024];

    while (pos < vn) {
        int len = vn - pos > 1024 ? 1024 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_mt63_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    {
        int r = fldi_mt63_rx_flush(m, out + n, cap - n);

        if (r < 0)
            return -1;
        n += r;
    }
    return n;
}

static void check_rx(const char *tag, fldi_mt63_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en)
{
    fldi_mt63_t *m = fldi_mt63_alloc(cfg);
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
    fldi_mt63_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_500s.wav",
            mt63_tx_500s_rate, &mt63_tx_500s, &mt63_tx_500s_n) != 0) {
        printf("cannot load mt63_tx_500s.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_500l.wav",
            mt63_tx_500l_rate, &mt63_tx_500l, &mt63_tx_500l_n) != 0) {
        printf("cannot load mt63_tx_500l.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_1000s.wav",
            mt63_tx_1000s_rate, &mt63_tx_1000s, &mt63_tx_1000s_n) != 0) {
        printf("cannot load mt63_tx_1000s.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_1000l.wav",
            mt63_tx_1000l_rate, &mt63_tx_1000l, &mt63_tx_1000l_n) != 0) {
        printf("cannot load mt63_tx_1000l.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_2000s.wav",
            mt63_tx_2000s_rate, &mt63_tx_2000s, &mt63_tx_2000s_n) != 0) {
        printf("cannot load mt63_tx_2000s.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_2000l.wav",
            mt63_tx_2000l_rate, &mt63_tx_2000l, &mt63_tx_2000l_n) != 0) {
        printf("cannot load mt63_tx_2000l.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_8bit.wav",
            mt63_tx_8bit_rate, &mt63_tx_8bit, &mt63_tx_8bit_n) != 0) {
        printf("cannot load mt63_tx_8bit.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mt63_tx_empty.wav",
            mt63_tx_empty_rate, &mt63_tx_empty, &mt63_tx_empty_n) != 0) {
        printf("cannot load mt63_tx_empty.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    fldi_mt63_config_t cfg, bad;
    fldi_mt63_t *m;

    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_500S;
    cfg.center_hz = 1000.0f;
    check_tx("tx-500s", &cfg, mt_msg, (int)sizeof(mt_msg) - 1,
        mt63_tx_500s, mt63_tx_500s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_500L;
    cfg.center_hz = 1000.0f;
    check_tx("tx-500l", &cfg, mt_msg, (int)sizeof(mt_msg) - 1,
        mt63_tx_500l, mt63_tx_500l_n);
    fldi_mt63_default_config(&cfg);
    check_tx("tx-1000s", &cfg, mt_msg,
        (int)sizeof(mt_msg) - 1, mt63_tx_1000s,
        mt63_tx_1000s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_1000L;
    check_tx("tx-1000l", &cfg, mt_msg,
        (int)sizeof(mt_msg) - 1, mt63_tx_1000l,
        mt63_tx_1000l_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_2000S;
    check_tx("tx-2000s", &cfg, mt_msg,
        (int)sizeof(mt_msg) - 1, mt63_tx_2000s,
        mt63_tx_2000s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_2000L;
    check_tx("tx-2000l", &cfg, mt_msg,
        (int)sizeof(mt_msg) - 1, mt63_tx_2000l,
        mt63_tx_2000l_n);
    fldi_mt63_default_config(&cfg);
    check_tx("tx-8bit", &cfg, mt_8bit, (int)sizeof(mt_8bit),
        mt63_tx_8bit, mt63_tx_8bit_n);
    fldi_mt63_default_config(&cfg);
    check_tx("tx-empty", &cfg, mt_msg, 0, mt63_tx_empty,
        mt63_tx_empty_n);

    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_500S;
    cfg.center_hz = 1000.0f;
    check_rx("rx-500s", &cfg, mt63_tx_500s, mt63_tx_500s_n,
        mt63_rx_500s, mt63_rx_500s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_500L;
    cfg.center_hz = 1000.0f;
    check_rx("rx-500l", &cfg, mt63_tx_500l, mt63_tx_500l_n,
        mt63_rx_500l, mt63_rx_500l_n);
    fldi_mt63_default_config(&cfg);
    check_rx("rx-1000s", &cfg, mt63_tx_1000s, mt63_tx_1000s_n,
        mt63_rx_1000s, mt63_rx_1000s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_1000L;
    check_rx("rx-1000l", &cfg, mt63_tx_1000l, mt63_tx_1000l_n,
        mt63_rx_1000l, mt63_rx_1000l_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_2000S;
    check_rx("rx-2000s", &cfg, mt63_tx_2000s, mt63_tx_2000s_n,
        mt63_rx_2000s, mt63_rx_2000s_n);
    fldi_mt63_default_config(&cfg);
    cfg.variant = FLDI_MT63_2000L;
    check_rx("rx-2000l", &cfg, mt63_tx_2000l, mt63_tx_2000l_n,
        mt63_rx_2000l, mt63_rx_2000l_n);
    fldi_mt63_default_config(&cfg);
    check_rx("rx-8bit", &cfg, mt63_tx_8bit, mt63_tx_8bit_n,
        mt63_rx_8bit, mt63_rx_8bit_n);
    fldi_mt63_default_config(&cfg);
    check_rx("rx-empty", &cfg, mt63_tx_empty, mt63_tx_empty_n,
        mt63_rx_empty, mt63_rx_empty_n);

    fldi_mt63_default_config(&cfg);
    check("default-variant",
        cfg.variant == FLDI_MT63_1000S);
    check("default-center", cfg.center_hz == 1500.0f);
    check("default-txlevel", cfg.txlevel_db == -3.0f);
    check("default-8bit", cfg.eight_bit == 1);
    check("default-integ", cfg.long_integral == 0);
    check("default-tones", cfg.use_tones == 1);
    check("default-twotones", cfg.two_tones == 1);
    check("default-tonedur", cfg.tone_duration == 4);
    check("default-sql", cfg.squelch_open == 1);
    check("native-rate",
        fldi_mt63_native_rate(FLDI_MT63_1000S) == 8000);
    check("native-rate-bad",
        fldi_mt63_native_rate(
            FLDI_MT63_VARIANT_COUNT) == -1);

    fldi_mt63_default_config(&cfg);
    m = fldi_mt63_alloc(&cfg);
    check("alloc", m != NULL);
    if (m != NULL) {
        float tone[16];
        char text[16];

        check("begin-span",
            fldi_mt63_tx_begin_span(m) == 8000 * 4 / 512 * 512);
        check("char-span",
            fldi_mt63_tx_char_span(m) == 2 * 200 * 4);
        check("end-span",
            fldi_mt63_tx_end_span(m) == 32 * 200 * 4);
        check("rxmax",
            fldi_mt63_rx_max_chars(m, 8000) >= 33);
        check("rxmax-null",
            fldi_mt63_rx_max_chars(NULL, 8) == -1);
        check("rx-null",
            fldi_mt63_rx_feed(NULL, NULL, 0, NULL, 0) == -1);
        check("rx-bad",
            fldi_mt63_rx_feed(m, NULL, 8, NULL, 0) == -1);
        check("putc-range",
            fldi_mt63_tx_putc(m, 256, NULL, 0) == -1);
        check("span-null",
            fldi_mt63_tx_begin_span(NULL) == -1);
        check("begin-null",
            fldi_mt63_tx_begin(NULL, NULL, 0) == -1);
        check("end-null",
            fldi_mt63_tx_end(NULL, NULL, 0) == -1);
        check("begin-trunc",
            fldi_mt63_tx_begin(m, tone, 4) == -2);
        check("flush-null",
            fldi_mt63_rx_flush(NULL, NULL, 0) == -1);
        check("flush-idle",
            fldi_mt63_rx_flush(m, text, 4) == 0);
        fldi_mt63_free(m);
        fldi_mt63_default_config(&cfg);
        m = fldi_mt63_alloc(&cfg);
        check("realloc", m != NULL);
        if (m != NULL) {
            char full[1024];
            int r = feed_rx(m, mt63_tx_1000s,
                mt63_tx_1000s_n, text, 4);

            check("rx-trunc", r == -1);
            fldi_mt63_reset_rx(m);
            memset(full, 0, sizeof(full));
            r = feed_rx(m, mt63_tx_1000s, mt63_tx_1000s_n,
                full, (int)sizeof(full));
            check("rx-reset",
                r == mt63_rx_1000s_n &&
                memcmp(full, mt63_rx_1000s,
                    (size_t)mt63_rx_1000s_n) == 0);
            fldi_mt63_free(m);
        }
    }

    fldi_mt63_default_config(&bad);
    bad.variant = FLDI_MT63_VARIANT_COUNT;
    check("alloc-bad-variant",
        fldi_mt63_alloc(&bad) == NULL);
    fldi_mt63_default_config(&bad);
    bad.center_hz = 5000.0f;
    check("alloc-bad-center",
        fldi_mt63_alloc(&bad) == NULL);
    fldi_mt63_default_config(&bad);
    bad.txlevel_db = (float)INFINITY;
    check("alloc-bad-txlevel",
        fldi_mt63_alloc(&bad) == NULL);
    fldi_mt63_default_config(&cfg);
    m = fldi_mt63_alloc(&cfg);
    check("alloc2", m != NULL);
    if (m != NULL) {
        check("apply-null",
            fldi_mt63_apply_config(m, NULL) == -1);
        check("apply-bad",
            fldi_mt63_apply_config(m, &bad) == -1);
        fldi_mt63_default_config(&cfg);
        cfg.variant = FLDI_MT63_2000L;
        check("apply-ok",
            fldi_mt63_apply_config(m, &cfg) == 0);
        check("apply-span",
            fldi_mt63_tx_char_span(m) == 2 * 200 * 2);
        fldi_mt63_free(m);
    }
    fldi_mt63_free(NULL);
    fldi_mt63_default_config(NULL);
    return fails != 0;
}
