/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DTMF modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/dtmf.h>

#include "vectors/dtmf_meta.inc"
#include "wav.h"
#include "vectors/dtmf_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *dtmf_tx_def;
static int dtmf_tx_def_n;
static int16_t *dtmf_tx_mix;
static int dtmf_tx_mix_n;
static int16_t *dtmf_tx_gap;
static int dtmf_tx_gap_n;
static int16_t *dtmf_tx_inv;
static int dtmf_tx_inv_n;
static int16_t *dtmf_tx_dur;
static int dtmf_tx_dur_n;
static int16_t *dtmf_tx_dur4;
static int dtmf_tx_dur4_n;
static int16_t *dtmf_tx_r11;
static int dtmf_tx_r11_n;
static int16_t *dtmf_tx_two;
static int dtmf_tx_two_n;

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

static void check_tx(const char *tag, fldi_dtmf_config_t *cfg,
    const char *msg, const int16_t *vec, int txn)
{
    fldi_dtmf_t *m = fldi_dtmf_alloc(cfg);
    float *out;
    int total = 0, i, n, ok = 1, msgn = (int)strlen(msg);
    double worst = 0.0;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    out = (float *)malloc(((size_t)txn + 16) * sizeof(*out));
    if (out == NULL) {
        check(tag, 0);
        fldi_dtmf_free(m);
        return;
    }
    n = fldi_dtmf_tx_begin(m, out + total, txn + 16 - total);
    if (n != 0)
        ok = 0;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_dtmf_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_dtmf_tx_end(m, out + total,
            txn + 16 - total);
        if (n != 0)
            ok = 0;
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
    fldi_dtmf_free(m);
}

static int feed_rx(fldi_dtmf_t *m, const int16_t *vec, int vn,
    char *out, int cap, int tail)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_dtmf_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    memset(blk, 0, sizeof(blk));
    while (tail > 0) {
        int len = tail > 512 ? 512 : tail;
        int r = fldi_dtmf_rx_feed(m, blk, len, out + n,
            cap - n);

        if (r < 0)
            return -1;
        n += r;
        tail -= len;
    }
    return n;
}

static void check_rx(const char *tag, fldi_dtmf_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en, int tail)
{
    fldi_dtmf_t *m = fldi_dtmf_alloc(cfg);
    char got[1024];
    int n, ok = 1;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(got, 0, sizeof(got));
    n = feed_rx(m, vec, vn, got, (int)sizeof(got), tail);
    if (n != en)
        ok = 0;
    if (ok && en > 0 && memcmp(got, expect, (size_t)en) != 0)
        ok = 0;
    if (!ok)
        printf("%s got=%d want=%d\n", tag, n, en);
    check(tag, ok);
    fldi_dtmf_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_def.wav",
            dtmf_tx_def_rate, &dtmf_tx_def, &dtmf_tx_def_n) != 0) {
        printf("cannot load dtmf_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_mix.wav",
            dtmf_tx_mix_rate, &dtmf_tx_mix, &dtmf_tx_mix_n) != 0) {
        printf("cannot load dtmf_tx_mix.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_gap.wav",
            dtmf_tx_gap_rate, &dtmf_tx_gap, &dtmf_tx_gap_n) != 0) {
        printf("cannot load dtmf_tx_gap.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_inv.wav",
            dtmf_tx_inv_rate, &dtmf_tx_inv, &dtmf_tx_inv_n) != 0) {
        printf("cannot load dtmf_tx_inv.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_dur.wav",
            dtmf_tx_dur_rate, &dtmf_tx_dur, &dtmf_tx_dur_n) != 0) {
        printf("cannot load dtmf_tx_dur.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_dur4.wav",
            dtmf_tx_dur4_rate, &dtmf_tx_dur4, &dtmf_tx_dur4_n) != 0) {
        printf("cannot load dtmf_tx_dur4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_r11.wav",
            dtmf_tx_r11_rate, &dtmf_tx_r11, &dtmf_tx_r11_n) != 0) {
        printf("cannot load dtmf_tx_r11.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dtmf_tx_two.wav",
            dtmf_tx_two_rate, &dtmf_tx_two, &dtmf_tx_two_n) != 0) {
        printf("cannot load dtmf_tx_two.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    fldi_dtmf_config_t cfg, rxcfg, bad;
    fldi_dtmf_t *m;

    fldi_dtmf_default_config(&cfg);
    check_tx("tx-def", &cfg, "123", dtmf_tx_def,
        dtmf_tx_def_n);
    check_tx("tx-mix", &cfg, "1A*#0D9", dtmf_tx_mix,
        dtmf_tx_mix_n);
    check_tx("tx-gap", &cfg, "1 2", dtmf_tx_gap,
        dtmf_tx_gap_n);
    check_tx("tx-inv", &cfg, "1x2", dtmf_tx_inv,
        dtmf_tx_inv_n);
    cfg.duration_ms = 100;
    check_tx("tx-dur", &cfg, "12", dtmf_tx_dur,
        dtmf_tx_dur_n);
    cfg.duration_ms = 4;
    check_tx("tx-dur4", &cfg, "12", dtmf_tx_dur4,
        dtmf_tx_dur4_n);
    fldi_dtmf_default_config(&cfg);
    cfg.sample_rate = 11025;
    check_tx("tx-r11", &cfg, "123", dtmf_tx_r11,
        dtmf_tx_r11_n);
    fldi_dtmf_default_config(&cfg);
    check_tx("tx-two", &cfg, "12      34", dtmf_tx_two,
        dtmf_tx_two_n);

    fldi_dtmf_default_config(&rxcfg);
    check_rx("rx-def", &rxcfg, dtmf_tx_def, dtmf_tx_def_n,
        dtmf_rx_def, dtmf_rx_def_n, 4000);
    check_rx("rx-mix", &rxcfg, dtmf_tx_mix, dtmf_tx_mix_n,
        dtmf_rx_mix, dtmf_rx_mix_n, 4000);
    check_rx("rx-gap", &rxcfg, dtmf_tx_gap, dtmf_tx_gap_n,
        dtmf_rx_gap, dtmf_rx_gap_n, 4000);
    check_rx("rx-inv", &rxcfg, dtmf_tx_inv, dtmf_tx_inv_n,
        dtmf_rx_inv, dtmf_rx_inv_n, 4000);
    check_rx("rx-dur", &rxcfg, dtmf_tx_dur, dtmf_tx_dur_n,
        dtmf_rx_dur, dtmf_rx_dur_n, 4000);
    check_rx("rx-dur4", &rxcfg, dtmf_tx_dur4, dtmf_tx_dur4_n,
        dtmf_rx_dur4, dtmf_rx_dur4_n, 4000);
    rxcfg.sample_rate = 11025;
    check_rx("rx-r11", &rxcfg, dtmf_tx_r11, dtmf_tx_r11_n,
        dtmf_rx_r11, dtmf_rx_r11_n, 5513);
    fldi_dtmf_default_config(&rxcfg);
    check_rx("rx-two", &rxcfg, dtmf_tx_two, dtmf_tx_two_n,
        dtmf_rx_two, dtmf_rx_two_n, 4000);
    rxcfg.squelch_level = 100000.0;
    check_rx("rx-sql", &rxcfg, dtmf_tx_def, dtmf_tx_def_n,
        dtmf_rx_sql, dtmf_rx_sql_n, 4000);

    fldi_dtmf_default_config(&cfg);
    check("default-rate", cfg.sample_rate == 8000);
    check("default-duration", cfg.duration_ms == 50);
    check("default-txlevel", cfg.txlevel_db == -3.0f);
    check("default-sql", cfg.squelch_level == 5.0);

    fldi_dtmf_default_config(&cfg);
    m = fldi_dtmf_alloc(&cfg);
    check("alloc", m != NULL);
    if (m != NULL) {
        check("char-span",
            fldi_dtmf_tx_char_span(m) == 2 * 400);
        check("rxmax", fldi_dtmf_rx_max_chars(m, 512) >= 0);
        check("rx-null",
            fldi_dtmf_rx_feed(NULL, NULL, 0, NULL, 0) == -1);
        check("rx-bad",
            fldi_dtmf_rx_feed(m, NULL, 8, NULL, 0) == -1);
        check("rxmax-null",
            fldi_dtmf_rx_max_chars(NULL, 8) == -1);
        check("putc-range",
            fldi_dtmf_tx_putc(m, 256, NULL, 0) == -1);
        check("span-null",
            fldi_dtmf_tx_char_span(NULL) == -1);
        check("begin-null",
            fldi_dtmf_tx_begin(NULL, NULL, 0) == -1);
        check("end-null",
            fldi_dtmf_tx_end(NULL, NULL, 0) == -1);
        fldi_dtmf_reset_rx(m);
        fldi_dtmf_free(m);
    }

    fldi_dtmf_default_config(&bad);
    bad.sample_rate = 1000;
    check("alloc-bad-rate", fldi_dtmf_alloc(&bad) == NULL);
    fldi_dtmf_default_config(&bad);
    bad.duration_ms = 3;
    check("alloc-bad-duration",
        fldi_dtmf_alloc(&bad) == NULL);
    fldi_dtmf_default_config(&cfg);
    m = fldi_dtmf_alloc(&cfg);
    check("alloc2", m != NULL);
    if (m != NULL) {
        check("apply-null",
            fldi_dtmf_apply_config(m, NULL) == -1);
        bad.duration_ms = 0;
        check("apply-bad",
            fldi_dtmf_apply_config(m, &bad) == -1);
        fldi_dtmf_default_config(&cfg);
        cfg.sample_rate = 11025;
        check("apply-ok",
            fldi_dtmf_apply_config(m, &cfg) == 0);
        check("apply-span",
            fldi_dtmf_tx_char_span(m) == 2 * 551);
        fldi_dtmf_free(m);
    }
    fldi_dtmf_free(NULL);
    return fails != 0;
}
