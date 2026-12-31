/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Feldhell modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/feld.h>

#include "vectors/feld_meta.inc"
#include "wav.h"
#include "vectors/feld_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *feld_tx_fh;
static int feld_tx_fh_n;
static int16_t *feld_tx_sh;
static int feld_tx_sh_n;
static int16_t *feld_tx_x5;
static int feld_tx_x5_n;
static int16_t *feld_tx_x9;
static int feld_tx_x9_n;
static int16_t *feld_tx_f245;
static int feld_tx_f245_n;
static int16_t *feld_tx_f105;
static int feld_tx_f105_n;
static int16_t *feld_tx_h80;
static int feld_tx_h80_n;
static int16_t *feld_tx_idle;
static int feld_tx_idle_n;
static int16_t *feld_tx_font;
static int feld_tx_font_n;
static int16_t *feld_tx_xw;
static int feld_tx_xw_n;
static int16_t *feld_tx_rev;
static int feld_tx_rev_n;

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

static void check_tx(const char *tag, fldi_feld_config_t *cfg,
    const char *msg, int nidle, const int16_t *vec, int txn)
{
    fldi_feld_t *m = fldi_feld_alloc(cfg);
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
        fldi_feld_free(m);
        return;
    }
    n = fldi_feld_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_feld_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    for (i = 0; ok && i < nidle; i++) {
        n = fldi_feld_tx_idle(m, out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_feld_tx_end(m, out + total,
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
    fldi_feld_free(m);
}

static int feed_rx(fldi_feld_t *m, const int16_t *vec, int vn,
    unsigned char *out, int cap)
{
    int n = 0, pos = 0;
    float blk[512];

    while (pos < vn) {
        int len = vn - pos > 512 ? 512 : vn - pos;
        int k, r;

        for (k = 0; k < len; k++)
            blk[k] = (float)((double)vec[pos + k] / 32768.0);
        r = fldi_feld_rx_feed(m, blk, len, out + n, cap - n);
        if (r < 0)
            return -1;
        n += r;
        pos += len;
    }
    return n;
}

static void check_rx(const char *tag, fldi_feld_config_t *cfg,
    const int16_t *vec, int vn, const unsigned char *expect,
    int en, int skip)
{
    fldi_feld_t *m = fldi_feld_alloc(cfg);
    unsigned char *got;
    int n, ok = 1, i;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    got = (unsigned char *)malloc(
        (size_t)(en > 0 ? en : 1) + 16);
    if (got == NULL) {
        check(tag, 0);
        fldi_feld_free(m);
        return;
    }
    memset(got, 0, (size_t)(en > 0 ? en : 1) + 16);
    n = feed_rx(m, vec, vn, got, en + 16);
    if (n != en)
        ok = 0;
    for (i = ok ? skip : en; i < en; i++) {
        int d = abs((int)got[i] - (int)expect[i]);

        if (d > 1)
            ok = 0;
    }
    if (!ok)
        printf("%s got=%d want=%d\n", tag, n, en);
    check(tag, ok);
    free(got);
    fldi_feld_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_fh.wav",
            feld_tx_fh_rate, &feld_tx_fh, &feld_tx_fh_n) != 0) {
        printf("cannot load feld_tx_fh.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_sh.wav",
            feld_tx_sh_rate, &feld_tx_sh, &feld_tx_sh_n) != 0) {
        printf("cannot load feld_tx_sh.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_x5.wav",
            feld_tx_x5_rate, &feld_tx_x5, &feld_tx_x5_n) != 0) {
        printf("cannot load feld_tx_x5.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_x9.wav",
            feld_tx_x9_rate, &feld_tx_x9, &feld_tx_x9_n) != 0) {
        printf("cannot load feld_tx_x9.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_f245.wav",
            feld_tx_f245_rate, &feld_tx_f245, &feld_tx_f245_n) != 0) {
        printf("cannot load feld_tx_f245.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_f105.wav",
            feld_tx_f105_rate, &feld_tx_f105, &feld_tx_f105_n) != 0) {
        printf("cannot load feld_tx_f105.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_h80.wav",
            feld_tx_h80_rate, &feld_tx_h80, &feld_tx_h80_n) != 0) {
        printf("cannot load feld_tx_h80.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_idle.wav",
            feld_tx_idle_rate, &feld_tx_idle, &feld_tx_idle_n) != 0) {
        printf("cannot load feld_tx_idle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_font.wav",
            feld_tx_font_rate, &feld_tx_font, &feld_tx_font_n) != 0) {
        printf("cannot load feld_tx_font.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_xw.wav",
            feld_tx_xw_rate, &feld_tx_xw, &feld_tx_xw_n) != 0) {
        printf("cannot load feld_tx_xw.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "feld_tx_rev.wav",
            feld_tx_rev_rate, &feld_tx_rev, &feld_tx_rev_n) != 0) {
        printf("cannot load feld_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    fldi_feld_config_t cfg, rxcfg, bad;
    fldi_feld_t *m;

    fldi_feld_default_config(&cfg);
    check_tx("tx-fh", &cfg, "HI", 0, feld_tx_fh,
        feld_tx_fh_n);
    cfg.variant = FLDI_FELD_SH;
    check_tx("tx-sh", &cfg, "HI", 0, feld_tx_sh,
        feld_tx_sh_n);
    cfg.variant = FLDI_FELD_X5;
    check_tx("tx-x5", &cfg, "HI", 0, feld_tx_x5,
        feld_tx_x5_n);
    cfg.variant = FLDI_FELD_X9;
    check_tx("tx-x9", &cfg, "HI", 0, feld_tx_x9,
        feld_tx_x9_n);
    cfg.variant = FLDI_FELD_FSKH245;
    check_tx("tx-f245", &cfg, "HI", 0, feld_tx_f245,
        feld_tx_f245_n);
    cfg.variant = FLDI_FELD_FSKH105;
    check_tx("tx-f105", &cfg, "HI", 0, feld_tx_f105,
        feld_tx_f105_n);
    cfg.variant = FLDI_FELD_H80;
    check_tx("tx-h80", &cfg, "HI", 0, feld_tx_h80,
        feld_tx_h80_n);
    fldi_feld_default_config(&cfg);
    check_tx("tx-idle", &cfg, "HI", 2, feld_tx_idle,
        feld_tx_idle_n);
    cfg.font = 0;
    check_tx("tx-font", &cfg, "HI", 0, feld_tx_font,
        feld_tx_font_n);
    cfg.font = 4;
    cfg.xmt_width = 2;
    check_tx("tx-xw", &cfg, "HI", 0, feld_tx_xw,
        feld_tx_xw_n);
    fldi_feld_default_config(&cfg);
    cfg.variant = FLDI_FELD_FSKH245;
    cfg.reverse = 1;
    check_tx("tx-rev", &cfg, "HI", 0, feld_tx_rev,
        feld_tx_rev_n);

    fldi_feld_default_config(&rxcfg);
    check_rx("rx-fh", &rxcfg, feld_tx_fh, feld_tx_fh_n,
        feld_rx_fh, feld_rx_fh_n, 0);
    rxcfg.variant = FLDI_FELD_SH;
    check_rx("rx-sh", &rxcfg, feld_tx_sh, feld_tx_sh_n,
        feld_rx_sh, feld_rx_sh_n, 0);
    rxcfg.variant = FLDI_FELD_X5;
    check_rx("rx-x5", &rxcfg, feld_tx_x5, feld_tx_x5_n,
        feld_rx_x5, feld_rx_x5_n, 320);
    rxcfg.variant = FLDI_FELD_X9;
    check_rx("rx-x9", &rxcfg, feld_tx_x9, feld_tx_x9_n,
        feld_rx_x9, feld_rx_x9_n, 400);
    rxcfg.variant = FLDI_FELD_FSKH245;
    check_rx("rx-f245", &rxcfg, feld_tx_f245, feld_tx_f245_n,
        feld_rx_f245, feld_rx_f245_n, 160);
    rxcfg.variant = FLDI_FELD_FSKH105;
    check_rx("rx-f105", &rxcfg, feld_tx_f105, feld_tx_f105_n,
        feld_rx_f105, feld_rx_f105_n, 0);
    rxcfg.variant = FLDI_FELD_H80;
    check_rx("rx-h80", &rxcfg, feld_tx_h80, feld_tx_h80_n,
        feld_rx_h80, feld_rx_h80_n, 160);
    fldi_feld_default_config(&rxcfg);
    check_rx("rx-idle", &rxcfg, feld_tx_idle, feld_tx_idle_n,
        feld_rx_idle, feld_rx_idle_n, 0);
    check_rx("rx-font", &rxcfg, feld_tx_font, feld_tx_font_n,
        feld_rx_font, feld_rx_font_n, 0);
    check_rx("rx-xw", &rxcfg, feld_tx_xw, feld_tx_xw_n,
        feld_rx_xw, feld_rx_xw_n, 0);
    rxcfg.variant = FLDI_FELD_FSKH245;
    rxcfg.reverse = 1;
    check_rx("rx-rev", &rxcfg, feld_tx_rev, feld_tx_rev_n,
        feld_rx_rev, feld_rx_rev_n, 160);
    fldi_feld_default_config(&rxcfg);
    rxcfg.squelch_on = 1;
    rxcfg.squelch_level = 101.0;
    check_rx("rx-sql", &rxcfg, feld_tx_fh, feld_tx_fh_n,
        feld_rx_sql, feld_rx_sql_n, 0);
    fldi_feld_default_config(&rxcfg);
    rxcfg.rcv_width = 1;
    rxcfg.blackboard = 1;
    check_rx("rx-rb", &rxcfg, feld_tx_fh, feld_tx_fh_n,
        feld_rx_rb, feld_rx_rb_n, 0);
    fldi_feld_default_config(&rxcfg);
    rxcfg.rcv_height = 14;
    check_rx("rx-rh", &rxcfg, feld_tx_fh, feld_tx_fh_n,
        feld_rx_rh, feld_rx_rh_n, 0);

    fldi_feld_default_config(&cfg);
    check("default-variant", cfg.variant == FLDI_FELD_FH);
    check("default-center", cfg.center_hz == 1500.0f);
    check("default-txlevel", cfg.txlevel_db == -3.0f);
    check("default-sql", cfg.squelch_on == 0);
    check("default-level", cfg.squelch_level == 5.0);
    check("default-reverse", cfg.reverse == 0);
    check("default-font", cfg.font == 4);
    check("default-xmtwidth", cfg.xmt_width == 1);
    check("default-idle", cfg.xmt_idle_dots == 0);
    check("default-pulse", cfg.pulse_shape == 1);
    check("default-rcvwidth", cfg.rcv_width == 2);
    check("default-rcvheight", cfg.rcv_height == 20);
    check("default-blackboard", cfg.blackboard == 0);
    check("default-agc", cfg.agc_speed == 2);
    check("rate", fldi_feld_native_rate(FLDI_FELD_FH) == 8000);
    check("rate-bad",
        fldi_feld_native_rate(FLDI_FELD_VARIANT_COUNT) == -1);

    fldi_feld_default_config(&cfg);
    m = fldi_feld_alloc(&cfg);
    check("alloc", m != NULL);
    if (m != NULL) {
        float head[30000];
        int hn = fldi_feld_tx_begin(m, head, 30000);

        check("begin-span",
            hn > 0 && fldi_feld_tx_begin_span(m) >= hn);
        check("char-span",
            fldi_feld_tx_char_span(m) > 0);
        check("idle-span",
            fldi_feld_tx_idle_span(m) > 0);
        check("end-span", fldi_feld_tx_end_span(m) > 0);
        check("rxmax", fldi_feld_rx_max_chars(m, 512) >= 0);
        check("rx-null",
            fldi_feld_rx_feed(NULL, NULL, 0, NULL, 0) == -1);
        check("rx-bad",
            fldi_feld_rx_feed(m, NULL, 8, NULL, 0) == -1);
        check("rxmax-null",
            fldi_feld_rx_max_chars(NULL, 8) == -1);
        check("putc-range",
            fldi_feld_tx_putc(m, 256, NULL, 0) == -1);
        check("span-null",
            fldi_feld_tx_begin_span(NULL) == -1);
        fldi_feld_reset_rx(m);
        fldi_feld_free(m);
    }

    fldi_feld_default_config(&bad);
    bad.variant = (fldi_feld_variant_t)99;
    check("alloc-bad-variant", fldi_feld_alloc(&bad) == NULL);
    fldi_feld_default_config(&bad);
    bad.font = 15;
    check("alloc-bad-font", fldi_feld_alloc(&bad) == NULL);
    fldi_feld_default_config(&bad);
    bad.rcv_width = 5;
    check("alloc-bad-rcvwidth",
        fldi_feld_alloc(&bad) == NULL);
    fldi_feld_default_config(&bad);
    bad.rcv_height = 43;
    check("alloc-bad-rcvheight",
        fldi_feld_alloc(&bad) == NULL);
    fldi_feld_default_config(&cfg);
    m = fldi_feld_alloc(&cfg);
    check("alloc2", m != NULL);
    if (m != NULL) {
        check("apply-null",
            fldi_feld_apply_config(m, NULL) == -1);
        bad.rcv_height = 0;
        check("apply-bad",
            fldi_feld_apply_config(m, &bad) == -1);
        fldi_feld_default_config(&cfg);
        cfg.variant = FLDI_FELD_X5;
        check("apply-ok",
            fldi_feld_apply_config(m, &cfg) == 0);
        check("apply-rate",
            fldi_feld_native_rate(cfg.variant) == 8000);
        fldi_feld_free(m);
    }
    fldi_feld_free(NULL);
    return fails != 0;
}
