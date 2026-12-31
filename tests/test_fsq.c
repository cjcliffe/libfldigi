/* SPDX-License-Identifier: GPL-3.0-or-later */
/* FSQ modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/fsq.h>

#include "vectors/fsq_meta.inc"
#include "wav.h"
#include "vectors/fsq_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *fsq_tx_def;
static int fsq_tx_def_n;
static int16_t *fsq_tx_und;
static int fsq_tx_und_n;
static int16_t *fsq_tx_mix;
static int fsq_tx_mix_n;
static int16_t *fsq_tx_nul;
static int fsq_tx_nul_n;
static int16_t *fsq_tx_m15;
static int fsq_tx_m15_n;
static int16_t *fsq_tx_m2;
static int fsq_tx_m2_n;
static int16_t *fsq_tx_m3;
static int fsq_tx_m3_n;
static int16_t *fsq_tx_m45;
static int fsq_tx_m45_n;
static int16_t *fsq_tx_m6;
static int fsq_tx_m6_n;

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

static void check_tx(const char *tag, fldi_fsq_config_t *cfg,
    const unsigned char *msg, int msgn, const int16_t *vec,
    int txn)
{
    fldi_fsq_t *m = fldi_fsq_alloc(cfg);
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
        fldi_fsq_free(m);
        return;
    }
    n = fldi_fsq_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_fsq_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_fsq_tx_end(m, out + total, txn + 16 - total);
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
    fldi_fsq_free(m);
}

static int feed_rx(fldi_fsq_t *m, const int16_t *vec, int vn,
    char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_fsq_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    return n;
}

static void check_rx(const char *tag, fldi_fsq_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en)
{
    fldi_fsq_t *m = fldi_fsq_alloc(cfg);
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
    fldi_fsq_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_def.wav",
            fsq_tx_def_rate, &fsq_tx_def, &fsq_tx_def_n) != 0) {
        printf("cannot load fsq_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_und.wav",
            fsq_tx_und_rate, &fsq_tx_und, &fsq_tx_und_n) != 0) {
        printf("cannot load fsq_tx_und.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_mix.wav",
            fsq_tx_mix_rate, &fsq_tx_mix, &fsq_tx_mix_n) != 0) {
        printf("cannot load fsq_tx_mix.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_nul.wav",
            fsq_tx_nul_rate, &fsq_tx_nul, &fsq_tx_nul_n) != 0) {
        printf("cannot load fsq_tx_nul.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_m15.wav",
            fsq_tx_m15_rate, &fsq_tx_m15, &fsq_tx_m15_n) != 0) {
        printf("cannot load fsq_tx_m15.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_m2.wav",
            fsq_tx_m2_rate, &fsq_tx_m2, &fsq_tx_m2_n) != 0) {
        printf("cannot load fsq_tx_m2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_m3.wav",
            fsq_tx_m3_rate, &fsq_tx_m3, &fsq_tx_m3_n) != 0) {
        printf("cannot load fsq_tx_m3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_m45.wav",
            fsq_tx_m45_rate, &fsq_tx_m45, &fsq_tx_m45_n) != 0) {
        printf("cannot load fsq_tx_m45.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "fsq_tx_m6.wav",
            fsq_tx_m6_rate, &fsq_tx_m6, &fsq_tx_m6_n) != 0) {
        printf("cannot load fsq_tx_m6.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    static const unsigned char msg[] = "QUICK BROWN FOX 123?";
    static const unsigned char mix[] = "The Quick Brown 123?";
    static const unsigned char nul[] = { 'A', 0, 'B' };
    static const unsigned char one[] = "E";
    fldi_fsq_config_t cfg, rxcfg, bad;
    fldi_fsq_t *m;

    fldi_fsq_default_config(&cfg);
    cfg.variant = FLDI_FSQ_45;
    cfg.directed = 1;
    snprintf(cfg.callsign, sizeof(cfg.callsign), "K1AA");
    check_tx("tx-def", &cfg, msg, 20, fsq_tx_def,
        fsq_tx_def_n);
    cfg.directed = 0;
    check_tx("tx-und", &cfg, msg, 20, fsq_tx_und,
        fsq_tx_und_n);
    cfg.directed = 1;
    check_tx("tx-mix", &cfg, mix, 20, fsq_tx_mix,
        fsq_tx_mix_n);
    check_tx("tx-nul", &cfg, nul, 3, fsq_tx_nul,
        fsq_tx_nul_n);
    cfg.variant = FLDI_FSQ_15;
    check_tx("tx-m15", &cfg, one, 1, fsq_tx_m15,
        fsq_tx_m15_n);
    cfg.variant = FLDI_FSQ_20;
    check_tx("tx-m2", &cfg, one, 1, fsq_tx_m2, fsq_tx_m2_n);
    cfg.variant = FLDI_FSQ_30;
    check_tx("tx-m3", &cfg, one, 1, fsq_tx_m3, fsq_tx_m3_n);
    cfg.variant = FLDI_FSQ_45;
    check_tx("tx-m45", &cfg, one, 1, fsq_tx_m45,
        fsq_tx_m45_n);
    cfg.variant = FLDI_FSQ_60;
    check_tx("tx-m6", &cfg, one, 1, fsq_tx_m6, fsq_tx_m6_n);

    fldi_fsq_default_config(&rxcfg);
    rxcfg.variant = FLDI_FSQ_45;
    check_rx("rx-def", &rxcfg, fsq_tx_def, fsq_tx_def_n,
        fsq_rx_def, fsq_rx_def_n);
    check_rx("rx-und", &rxcfg, fsq_tx_und, fsq_tx_und_n,
        fsq_rx_und, fsq_rx_und_n);
    check_rx("rx-mix", &rxcfg, fsq_tx_mix, fsq_tx_mix_n,
        fsq_rx_mix, fsq_rx_mix_n);
    check_rx("rx-nul", &rxcfg, fsq_tx_nul, fsq_tx_nul_n,
        fsq_rx_nul, fsq_rx_nul_n);
    rxcfg.variant = FLDI_FSQ_15;
    check_rx("rx-m15", &rxcfg, fsq_tx_m15, fsq_tx_m15_n,
        fsq_rx_m15, fsq_rx_m15_n);
    rxcfg.variant = FLDI_FSQ_20;
    check_rx("rx-m2", &rxcfg, fsq_tx_m2, fsq_tx_m2_n,
        fsq_rx_m2, fsq_rx_m2_n);
    rxcfg.variant = FLDI_FSQ_30;
    check_rx("rx-m3", &rxcfg, fsq_tx_m3, fsq_tx_m3_n,
        fsq_rx_m3, fsq_rx_m3_n);
    rxcfg.variant = FLDI_FSQ_45;
    check_rx("rx-m45", &rxcfg, fsq_tx_m45, fsq_tx_m45_n,
        fsq_rx_m45, fsq_rx_m45_n);
    rxcfg.variant = FLDI_FSQ_60;
    check_rx("rx-m6", &rxcfg, fsq_tx_m6, fsq_tx_m6_n,
        fsq_rx_m6, fsq_rx_m6_n);
    rxcfg.variant = FLDI_FSQ_45;
    rxcfg.squelch_on = 1;
    rxcfg.squelch_level = 101.0;
    check_rx("rx-sql", &rxcfg, fsq_tx_def, fsq_tx_def_n,
        fsq_rx_sql, fsq_rx_sql_n);

    fldi_fsq_default_config(&cfg);
    check("default-variant", cfg.variant == FLDI_FSQ_45);
    check("default-center", cfg.center_hz == 1500.0f);
    check("default-txlevel", cfg.txlevel_db == -3.0f);
    check("default-sql", cfg.squelch_on == 0);
    check("default-level", cfg.squelch_level == 5.0);
    check("default-directed", cfg.directed == 0);
    check("default-callsign", cfg.callsign[0] == '\0');
    check("rate", fldi_fsq_native_rate(FLDI_FSQ_15) == 12000);
    check("rate-bad",
        fldi_fsq_native_rate(FLDI_FSQ_VARIANT_COUNT) == -1);

    fldi_fsq_default_config(&cfg);
    cfg.variant = FLDI_FSQ_45;
    cfg.directed = 1;
    snprintf(cfg.callsign, sizeof(cfg.callsign), "K1AA");
    m = fldi_fsq_alloc(&cfg);
    check("alloc", m != NULL);
    if (m != NULL) {
        float head[70000];
        int hn = fldi_fsq_tx_begin(m, head, 70000);

        check("begin-span",
            hn > 0 && fldi_fsq_tx_begin_span(m) >= hn);
        check("char-span",
            fldi_fsq_tx_char_span(m) == 2 * 3072);
        check("idle-span",
            fldi_fsq_tx_idle_span(m) == 2 * 3072);
        check("end-span",
            fldi_fsq_tx_end_span(m) >= 6 * 3072 + 64);
        check("rxmax", fldi_fsq_rx_max_chars(m, 512) >= 0);
        check("rx-null",
            fldi_fsq_rx_feed(NULL, NULL, 0, NULL, 0) == -1);
        check("rx-bad",
            fldi_fsq_rx_feed(m, NULL, 8, NULL, 0) == -1);
        check("rxmax-null",
            fldi_fsq_rx_max_chars(NULL, 8) == -1);
        check("putc-range",
            fldi_fsq_tx_putc(m, 256, NULL, 0) == -1);
        check("span-null",
            fldi_fsq_tx_begin_span(NULL) == -1);
        fldi_fsq_reset_rx(m);
        fldi_fsq_free(m);
    }

    fldi_fsq_default_config(&bad);
    bad.variant = (fldi_fsq_variant_t)99;
    check("alloc-bad-variant", fldi_fsq_alloc(&bad) == NULL);
    fldi_fsq_default_config(&bad);
    bad.center_hz = 5000.0f;
    check("alloc-bad-center", fldi_fsq_alloc(&bad) == NULL);
    memset(bad.callsign, 'A', sizeof(bad.callsign));
    check("alloc-bad-callsign",
        fldi_fsq_alloc(&bad) == NULL);
    fldi_fsq_default_config(&cfg);
    m = fldi_fsq_alloc(&cfg);
    check("alloc2", m != NULL);
    if (m != NULL) {
        check("apply-null",
            fldi_fsq_apply_config(m, NULL) == -1);
        bad.variant = (fldi_fsq_variant_t)-1;
        check("apply-bad",
            fldi_fsq_apply_config(m, &bad) == -1);
        fldi_fsq_default_config(&cfg);
        cfg.variant = FLDI_FSQ_30;
        check("apply-ok",
            fldi_fsq_apply_config(m, &cfg) == 0);
        check("apply-symlen",
            fldi_fsq_tx_char_span(m) == 2 * 4096);
        fldi_fsq_free(m);
    }
    fldi_fsq_free(NULL);
    return fails != 0;
}
