/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PSK modem tests against FLDigi 4.1.23 oracle vectors. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <fldigi/psk.h>

#include "vectors/psk_meta.inc"
#include "wav.h"
#include "vectors/psk_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *psk_tx_def;
static int psk_tx_def_n;
static int16_t *psk_tx_qpsk;
static int psk_tx_qpsk_n;
static int16_t *psk_tx_r;
static int psk_tx_r_n;
static int16_t *psk_tx_8f;
static int psk_tx_8f_n;
static int16_t *psk_tx_rev;
static int psk_tx_rev_n;
static int16_t *psk_tx_idle;
static int psk_tx_idle_n;
static int16_t *psk_tx_ridle;
static int psk_tx_ridle_n;
static int16_t *psk_tx_mc;
static int psk_tx_mc_n;
static int16_t *psk_tx_ofdm;
static int psk_tx_ofdm_n;
static int16_t *psk_tx_ofdm5f;
static int psk_tx_ofdm5f_n;

static int fails = 0;

static void check(const char *tag, int ok)
{
    if (ok) {
        printf("ok %s\n", tag);
    } else {
        printf("FAIL %s\n", tag);
        fails++;
    }
}

static int contains(const char *hay, int hayn, const char *needle,
    int needlen)
{
    int i;

    if (needlen == 0)
        return 1;
    for (i = 0; i + needlen <= hayn; i++) {
        if (memcmp(hay + i, needle, (size_t)needlen) == 0)
            return 1;
    }
    return 0;
}

static void check_tx(const char *tag, fldi_psk_config_t *cfg,
    const unsigned char *msg, int msgn, int nodata,
    const int16_t *vec, int txn)
{
    fldi_psk_t *m = fldi_psk_alloc(cfg);
    float *out;
    int total = 0, i, n, ok = 1;
    double worst = 0.0;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    out = (float *)malloc(
        ((size_t)txn + 16) * sizeof(*out));
    if (out == NULL) {
        check(tag, 0);
        fldi_psk_free(m);
        return;
    }
    n = fldi_psk_tx_begin(m, out + total, txn + 16 - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_psk_tx_putc(m, msg[i], out + total,
            txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    for (i = 0; ok && i < nodata; i++) {
        n = fldi_psk_tx_idle(m, out + total, txn + 16 - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_psk_tx_end(m, out + total, txn + 16 - total);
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
        printf("%s got %d want %d worst %.3e\n", tag, total,
            txn, worst);
    check(tag, ok);
    free(out);
    fldi_psk_free(m);
}

static int feed_rx(fldi_psk_t *m, const int16_t *vec, int veclen,
    char *out, int cap)
{
    int pos = 0, total = 0;

    while (pos < veclen) {
        int len = veclen - pos > 512 ? 512 : veclen - pos;
        float chunk[512];
        int i, got;

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        got = fldi_psk_rx_feed(m, chunk, len, out + total,
            cap - total);
        if (got < 0)
            return -1;
        total += got;
        pos += len;
    }
    return total;
}

static void check_rx_exact(const char *tag,
    fldi_psk_config_t *cfg, const int16_t *vec, int veclen,
    const unsigned char *expect, int expectn)
{
    fldi_psk_t *m = fldi_psk_alloc(cfg);
    char got[4096];
    int n, ok = 1;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(got, 0, sizeof(got));
    n = feed_rx(m, vec, veclen, got, (int)sizeof(got));
    if (n != expectn)
        ok = 0;
    if (ok && n > 0 && memcmp(got, expect, (size_t)n) != 0)
        ok = 0;
    if (!ok)
        printf("%s got %d want %d\n", tag, n, expectn);
    check(tag, ok);
    fldi_psk_free(m);
}

static void check_rx_contains(const char *tag,
    fldi_psk_config_t *cfg, const int16_t *vec, int veclen,
    const char *expect, int lo, int hi)
{
    fldi_psk_t *m = fldi_psk_alloc(cfg);
    char got[4096];
    int n, ok = 1;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(got, 0, sizeof(got));
    n = feed_rx(m, vec, veclen, got, (int)sizeof(got));
    if (n < lo || n > hi)
        ok = 0;
    if (ok && !contains(got, n, expect, (int)strlen(expect)))
        ok = 0;
    if (!ok)
        printf("%s got %d want [%d,%d] contains %s\n", tag, n,
            lo, hi, expect);
    check(tag, ok);
    fldi_psk_free(m);
}

static void test_defaults_rates(void)
{
    fldi_psk_config_t cfg;
    int v, ok = 1;

    fldi_psk_default_config(&cfg);
    check("def-defaults",
        cfg.variant == FLDI_PSK_PSK31 &&
        cfg.center_hz == 1500.0f &&
        cfg.reverse == 0 &&
        cfg.txlevel_db == -3.0f &&
        cfg.squelch_on == 0 &&
        cfg.squelch_level == 50.0 &&
        cfg.afc_on == 1);
    for (v = 0; v < FLDI_PSK_VARIANT_COUNT; v++) {
        int want = 8000;

        if ((v >= FLDI_PSK_8PSK125 && v <= FLDI_PSK_8PSK1200F) ||
            (v >= FLDI_PSK_OFDM_500F &&
            v <= FLDI_PSK_OFDM_3500))
            want = 16000;
        if (fldi_psk_native_rate((fldi_psk_variant_t)v) != want)
            ok = 0;
    }
    check("def-rates", ok &&
        fldi_psk_native_rate((fldi_psk_variant_t)-1) == -1 &&
        fldi_psk_native_rate(FLDI_PSK_VARIANT_COUNT) == -1);
    check("def-alloc-null", fldi_psk_alloc(NULL) != NULL);
    {
        fldi_psk_t *m = fldi_psk_alloc(NULL);

        fldi_psk_free(m);
    }
    fldi_psk_free(NULL);
}

static void test_errors(void)
{
    fldi_psk_config_t cfg;
    fldi_psk_t *m;
    float fbuf[16];
    char cbuf[16];

    fldi_psk_default_config(&cfg);
    m = fldi_psk_alloc(&cfg);
    cfg.variant = FLDI_PSK_VARIANT_COUNT;
    check("err-alloc-bad", fldi_psk_alloc(&cfg) == NULL);
    check("err-rx-args",
        fldi_psk_rx_feed(NULL, fbuf, 4, cbuf, 16) == -1 &&
        fldi_psk_rx_feed(m, NULL, 4, cbuf, 16) == -1 &&
        fldi_psk_rx_feed(m, fbuf, -1, cbuf, 16) == -1 &&
        fldi_psk_rx_feed(m, fbuf, 4, NULL, 16) == -1 &&
        fldi_psk_rx_feed(m, fbuf, 4, cbuf, -1) == -1 &&
        fldi_psk_rx_max_chars(NULL, 4) == -1 &&
        fldi_psk_rx_max_chars(m, -1) == -1);
    check("err-tx-args",
        fldi_psk_tx_begin(NULL, fbuf, 16) == -1 &&
        fldi_psk_tx_begin(m, NULL, 16) == -1 &&
        fldi_psk_tx_begin(m, fbuf, -1) == -1 &&
        fldi_psk_tx_putc(NULL, 65, fbuf, 16) == -1 &&
        fldi_psk_tx_putc(m, -1, fbuf, 16) == -1 &&
        fldi_psk_tx_putc(m, 256, fbuf, 16) == -1 &&
        fldi_psk_tx_putc(m, 65, NULL, 16) == -1 &&
        fldi_psk_tx_putc(m, 65, fbuf, -1) == -1 &&
        fldi_psk_tx_idle(NULL, fbuf, 16) == -1 &&
        fldi_psk_tx_idle(m, NULL, 16) == -1 &&
        fldi_psk_tx_idle(m, fbuf, -1) == -1 &&
        fldi_psk_tx_end(NULL, fbuf, 16) == -1 &&
        fldi_psk_tx_end(m, NULL, 16) == -1 &&
        fldi_psk_tx_end(m, fbuf, -1) == -1 &&
        fldi_psk_tx_begin_span(NULL) == -1 &&
        fldi_psk_tx_char_span(NULL) == -1 &&
        fldi_psk_tx_idle_span(NULL) == -1 &&
        fldi_psk_tx_end_span(NULL) == -1);
    check("err-trunc",
        fldi_psk_tx_begin(m, fbuf, 4) == -2 &&
        fldi_psk_tx_putc(m, 65, fbuf, 4) == -2 &&
        fldi_psk_tx_idle(m, fbuf, 4) == -2 &&
        fldi_psk_tx_end(m, fbuf, 4) == -2);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_VARIANT_COUNT;
    check("err-apply", fldi_psk_apply_config(m, &cfg) == -1 &&
        fldi_psk_apply_config(NULL, &cfg) == -1 &&
        fldi_psk_apply_config(m, NULL) == -1);
    fldi_psk_reset_rx(NULL);
    fldi_psk_free(m);
}

static const unsigned char psk_msg[] = "The QUICK brown FOX 123?";
static const unsigned char psk_msg_a[] = "A";
static const unsigned char psk_msg_e[] = "E";
static const unsigned char psk_msg_med[] =
    "VVV The QUICK brown FOX 123? VVV The QUICK brown FOX 123? ";
static const unsigned char psk_msg_long[] =
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? "
    "The quick brown fox jumps over the lazy dog 1234567890? ";

static void test_tx(void)
{
    fldi_psk_config_t cfg;

    fldi_psk_default_config(&cfg);
    check_tx("tx-def", &cfg, psk_msg, (int)sizeof(psk_msg) - 1,
        0, psk_tx_def, psk_tx_def_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_QPSK31;
    check_tx("tx-qpsk", &cfg, psk_msg,
        (int)sizeof(psk_msg) - 1, 0, psk_tx_qpsk,
        psk_tx_qpsk_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_PSK125R;
    check_tx("tx-r", &cfg, psk_msg, (int)sizeof(psk_msg) - 1,
        0, psk_tx_r, psk_tx_r_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_8PSK125F;
    check_tx("tx-8f", &cfg, psk_msg, (int)sizeof(psk_msg) - 1,
        0, psk_tx_8f, psk_tx_8f_txn);
    fldi_psk_default_config(&cfg);
    cfg.reverse = 1;
    check_tx("tx-rev", &cfg, psk_msg, (int)sizeof(psk_msg) - 1,
        0, psk_tx_rev, psk_tx_rev_txn);
    fldi_psk_default_config(&cfg);
    check_tx("tx-idle", &cfg, psk_msg_a,
        (int)sizeof(psk_msg_a) - 1, 2, psk_tx_idle,
        psk_tx_idle_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_PSK125R;
    check_tx("tx-ridle", &cfg, psk_msg_a,
        (int)sizeof(psk_msg_a) - 1, 2, psk_tx_ridle,
        psk_tx_ridle_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_4X_PSK63R;
    check_tx("tx-mc", &cfg, psk_msg_med,
        (int)sizeof(psk_msg_med) - 1, 0, psk_tx_mc,
        psk_tx_mc_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_OFDM_2000;
    check_tx("tx-ofdm", &cfg, psk_msg_e,
        (int)sizeof(psk_msg_e) - 1, 0, psk_tx_ofdm,
        psk_tx_ofdm_txn);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_OFDM_500F;
    check_tx("tx-ofdm5f", &cfg, psk_msg_long,
        (int)sizeof(psk_msg_long) - 1, 0, psk_tx_ofdm5f,
        psk_tx_ofdm5f_txn);
}

static void test_rx(void)
{
    fldi_psk_config_t cfg;

    fldi_psk_default_config(&cfg);
    cfg.afc_on = 0;
    check_rx_exact("rx-def", &cfg, psk_tx_def, psk_tx_def_n,
        psk_rx_def, psk_rx_def_n);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_QPSK31;
    cfg.afc_on = 0;
    check_rx_exact("rx-qpsk", &cfg, psk_tx_qpsk, psk_tx_qpsk_n,
        psk_rx_qpsk, psk_rx_qpsk_n);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_PSK125R;
    cfg.afc_on = 0;
    check_rx_exact("rx-r", &cfg, psk_tx_r, psk_tx_r_n,
        psk_rx_r, psk_rx_r_n);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_8PSK125F;
    cfg.afc_on = 0;
    check_rx_exact("rx-8f", &cfg, psk_tx_8f, psk_tx_8f_n,
        psk_rx_8f, psk_rx_8f_n);
    fldi_psk_default_config(&cfg);
    cfg.reverse = 1;
    cfg.afc_on = 0;
    check_rx_exact("rx-rev", &cfg, psk_tx_rev, psk_tx_rev_n,
        psk_rx_rev, psk_rx_rev_n);
    fldi_psk_default_config(&cfg);
    cfg.afc_on = 0;
    check_rx_exact("rx-idle", &cfg, psk_tx_idle, psk_tx_idle_n,
        psk_rx_idle, psk_rx_idle_n);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_PSK125R;
    cfg.afc_on = 0;
    check_rx_exact("rx-ridle", &cfg, psk_tx_ridle,
        psk_tx_ridle_n, psk_rx_ridle, psk_rx_ridle_n);
    fldi_psk_default_config(&cfg);
    cfg.afc_on = 0;
    cfg.squelch_on = 1;
    cfg.squelch_level = 100.0;
    check_rx_exact("rx-sql", &cfg, psk_tx_def, psk_tx_def_n,
        psk_rx_sql, psk_rx_sql_n);
    fldi_psk_default_config(&cfg);
    check_rx_exact("rx-afc", &cfg, psk_tx_def, psk_tx_def_n,
        psk_rx_afc, psk_rx_afc_n);
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_OFDM_2000;
    cfg.afc_on = 0;
    check_rx_exact("rx-ofdm", &cfg, psk_tx_ofdm, psk_tx_ofdm_n,
        psk_rx_ofdm, psk_rx_ofdm_n);
    /* Multi-carrier cold-start garbage depends on upstream
     * stack garbage (see sync.md); pin the message. */
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_4X_PSK63R;
    cfg.afc_on = 0;
    check_rx_contains("rx-mc", &cfg, psk_tx_mc, psk_tx_mc_n,
        "QUICK", 60, 85);
    /* Vestigial AFC bin decisions amplify 1-ulp platform math
     * differences; pin the message. */
    fldi_psk_default_config(&cfg);
    cfg.variant = FLDI_PSK_OFDM_500F;
    cfg.afc_on = 0;
    check_rx_contains("rx-ofdm5f", &cfg, psk_tx_ofdm5f,
        psk_tx_ofdm5f_n, "quick brown", 1090, 1140);
}

typedef struct {
    const char *tag;
    fldi_psk_variant_t variant;
    int msgid;
    int pad;
    int txn;
    const char *expect;
    int lo;
    int hi;
} psk_sweep_case;

static const psk_sweep_case psk_sweep[] = {
    { "sw-b31", FLDI_PSK_PSK31, 0, 16384, 20736, "E", 1, 8 },
    { "sw-b63", FLDI_PSK_PSK63, 0, 16384, 19584, "E", 1, 8 },
    { "sw-b63f", FLDI_PSK_PSK63F, 0, 16384, 39680, "E", 1, 10 },
    { "sw-b125", FLDI_PSK_PSK125, 0, 16384, 19008, "E", 1, 8 },
    { "sw-b250", FLDI_PSK_PSK250, 0, 16384, 18720, "E", 1, 8 },
    { "sw-b500", FLDI_PSK_PSK500, 0, 16384, 18576, "E", 1, 8 },
    { "sw-b1000", FLDI_PSK_PSK1000, 0, 16384, 4168, "E", 1, 8 },
    { "sw-q31", FLDI_PSK_QPSK31, 1, 65536, 137728, "QUICK",
        40, 70 },
    { "sw-q63", FLDI_PSK_QPSK63, 0, 16384, 19584, "E", 1, 8 },
    { "sw-q125", FLDI_PSK_QPSK125, 0, 16384, 19008, "E", 1, 8 },
    { "sw-q250", FLDI_PSK_QPSK250, 0, 16384, 18720, "E", 1, 8 },
    { "sw-q500", FLDI_PSK_QPSK500, 0, 16384, 18576, "E", 1, 8 },
    { "sw-8-125", FLDI_PSK_8PSK125, 0, 32768, 33024, "E",
        15, 40 },
    { "sw-8-250", FLDI_PSK_8PSK250, 0, 32768, 25728, "E",
        15, 40 },
    { "sw-8-500", FLDI_PSK_8PSK500, 0, 32768, 22080, "E",
        15, 40 },
    { "sw-8-1000", FLDI_PSK_8PSK1000, 0, 32768, 20256, "E",
        15, 40 },
    { "sw-8-125fl", FLDI_PSK_8PSK125FL, 1, 131072, 107136,
        "QUICK", 130, 200 },
    { "sw-8-250fl", FLDI_PSK_8PSK250FL, 1, 131072, 68864,
        "QUICK", 160, 250 },
    { "sw-8-125f", FLDI_PSK_8PSK125F, 1, 131072, 107136,
        "QUICK", 110, 180 },
    { "sw-8-250f", FLDI_PSK_8PSK250F, 1, 131072, 68864,
        "QUICK", 135, 220 },
    { "sw-8-500f", FLDI_PSK_8PSK500F, 1, 131072, 38944,
        "QUICK", 230, 350 },
    { "sw-8-1000f", FLDI_PSK_8PSK1000F, 1, 131072, 32208,
        "QUICK", 255, 390 },
    { "sw-8-1200f", FLDI_PSK_8PSK1200F, 1, 131072, 43804,
        "QUICK", 375, 570 },
    { "sw-ofdm-500f", FLDI_PSK_OFDM_500F, 2, 131072, 493056,
        "quick brown", 890, 1340 },
    { "sw-ofdm-750f", FLDI_PSK_OFDM_750F, 2, 131072, 270336,
        "quick brown", 1480, 2240 },
    { "sw-ofdm-2000f", FLDI_PSK_OFDM_2000F, 2, 131072, 88064,
        "quick brown", 1050, 1590 },
    { "sw-ofdm-2000", FLDI_PSK_OFDM_2000, 0, 32768, 28416,
        "E", 20, 50 },
    { "sw-ofdm-3500", FLDI_PSK_OFDM_3500, 0, 32768, 17088,
        "E", 30, 70 },
    { "sw-r-125", FLDI_PSK_PSK125R, 1, 65536, 86400, "QUICK",
        45, 80 },
    { "sw-r-250", FLDI_PSK_PSK250R, 1, 65536, 60608, "QUICK",
        40, 75 },
    { "sw-r-500", FLDI_PSK_PSK500R, 1, 65536, 47712, "QUICK",
        60, 105 },
    { "sw-r-1000", FLDI_PSK_PSK1000R, 1, 65536, 24880,
        "QUICK", 55, 95 },
    { "sw-m4x63r", FLDI_PSK_4X_PSK63R, 1, 65536, 44288,
        "QUICK", 55, 95 },
    { "sw-m5x63r", FLDI_PSK_5X_PSK63R, 1, 65536, 75264,
        "QUICK", 55, 95 },
    { "sw-m10x63r", FLDI_PSK_10X_PSK63R, 1, 65536, 38656,
        "QUICK", 70, 115 },
    { "sw-m20x63r", FLDI_PSK_20X_PSK63R, 1, 65536, 20480,
        "QUICK", 75, 125 },
    { "sw-m32x63r", FLDI_PSK_32X_PSK63R, 1, 65536, 13568,
        "QUICK", 65, 110 },
    { "sw-m4x125r", FLDI_PSK_4X_PSK125R, 1, 65536, 47744,
        "QUICK", 50, 90 },
    { "sw-m5x125r", FLDI_PSK_5X_PSK125R, 1, 65536, 38656,
        "QUICK", 55, 95 },
    { "sw-m10x125r", FLDI_PSK_10X_PSK125R, 1, 65536, 20352,
        "QUICK", 65, 110 },
    { "sw-m12x125", FLDI_PSK_12X_PSK125, 0, 16384, 3456, "E",
        1, 10 },
    { "sw-m12x125r", FLDI_PSK_12X_PSK125R, 1, 65536, 17344,
        "QUICK", 70, 115 },
    { "sw-m16x125r", FLDI_PSK_16X_PSK125R, 1, 65536, 13504,
        "QUICK", 70, 120 },
    { "sw-m2x250r", FLDI_PSK_2X_PSK250R, 1, 65536, 47712,
        "QUICK", 40, 75 },
    { "sw-m3x250r", FLDI_PSK_3X_PSK250R, 1, 65536, 32512,
        "QUICK", 55, 105 },
    { "sw-m5x250r", FLDI_PSK_5X_PSK250R, 1, 65536, 33440,
        "QUICK", 50, 90 },
    { "sw-m6x250", FLDI_PSK_6X_PSK250, 0, 16384, 7552, "E",
        1, 10 },
    { "sw-m6x250r", FLDI_PSK_6X_PSK250R, 1, 65536, 28224,
        "QUICK", 50, 90 },
    { "sw-m7x250r", FLDI_PSK_7X_PSK250R, 1, 65536, 24512,
        "QUICK", 55, 100 },
    { "sw-m2x500", FLDI_PSK_2X_PSK500, 0, 16384, 10304, "E",
        1, 10 },
    { "sw-m4x500", FLDI_PSK_4X_PSK500, 0, 16384, 6176, "E",
        1, 10 },
    { "sw-m2x500r", FLDI_PSK_2X_PSK500R, 1, 65536, 41264,
        "QUICK", 60, 100 },
    { "sw-m3x500r", FLDI_PSK_3X_PSK500R, 1, 65536, 28208,
        "QUICK", 65, 110 },
    { "sw-m4x500r", FLDI_PSK_4X_PSK500R, 1, 65536, 21664,
        "QUICK", 65, 115 },
    { "sw-m2x800", FLDI_PSK_2X_PSK800, 0, 16384, 7208, "E",
        1, 10 },
    { "sw-m2x800r", FLDI_PSK_2X_PSK800R, 1, 65536, 26558,
        "QUICK", 65, 110 },
    { "sw-m2x1000", FLDI_PSK_2X_PSK1000, 0, 16384, 10272,
        "E", 1, 10 },
    { "sw-m2x1000r", FLDI_PSK_2X_PSK1000R, 1, 65536, 21656,
        "QUICK", 65, 115 },
};

static void test_sweep_one(const psk_sweep_case *c)
{
    fldi_psk_config_t cfg;
    fldi_psk_t *tx, *rx;
    const unsigned char *msg;
    int msgn, total = 0, i, n, ok = 1;
    float *audio;
    char text[4096];
    int ntext = 0, pos = 0;

    if (c->msgid == 0) {
        msg = psk_msg_e;
        msgn = (int)sizeof(psk_msg_e) - 1;
    } else if (c->msgid == 1) {
        msg = psk_msg_med;
        msgn = (int)sizeof(psk_msg_med) - 1;
    } else {
        msg = psk_msg_long;
        msgn = (int)sizeof(psk_msg_long) - 1;
    }
    fldi_psk_default_config(&cfg);
    cfg.variant = c->variant;
    cfg.afc_on = 0;
    tx = fldi_psk_alloc(&cfg);
    rx = fldi_psk_alloc(&cfg);
    audio = (float *)malloc(
        ((size_t)c->txn + (size_t)c->pad) * sizeof(*audio));
    if (tx == NULL || rx == NULL || audio == NULL) {
        check(c->tag, 0);
        free(audio);
        fldi_psk_free(tx);
        fldi_psk_free(rx);
        return;
    }
    n = fldi_psk_tx_begin(tx, audio + total, c->txn - total);
    if (n < 0)
        ok = 0;
    else
        total += n;
    for (i = 0; ok && i < msgn; i++) {
        n = fldi_psk_tx_putc(tx, msg[i], audio + total,
            c->txn - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (ok) {
        n = fldi_psk_tx_end(tx, audio + total, c->txn - total);
        if (n < 0)
            ok = 0;
        else
            total += n;
    }
    if (total != c->txn)
        ok = 0;
    for (i = 0; ok && i < c->pad; i++)
        audio[total + i] = 0.0f;
    memset(text, 0, sizeof(text));
    while (ok && pos < total + c->pad) {
        int len = total + c->pad - pos > 512 ?
            512 : total + c->pad - pos;
        int got = fldi_psk_rx_feed(rx, audio + pos, len,
            text + ntext, (int)sizeof(text) - ntext);

        if (got < 0) {
            ok = 0;
            break;
        }
        ntext += got;
        pos += len;
    }
    if (ntext < c->lo || ntext > c->hi)
        ok = 0;
    if (ok && !contains(text, ntext, c->expect,
            (int)strlen(c->expect)))
        ok = 0;
    if (!ok)
        printf("%s tx=%d(%d) rx=%d [%d,%d]\n", c->tag, total,
            c->txn, ntext, c->lo, c->hi);
    check(c->tag, ok);
    free(audio);
    fldi_psk_free(tx);
    fldi_psk_free(rx);
}

static void test_sweep(void)
{
    size_t i;

    for (i = 0; i < sizeof(psk_sweep) / sizeof(psk_sweep[0]);
        i++)
        test_sweep_one(&psk_sweep[i]);
}

static void test_spans(void)
{
    fldi_psk_config_t cfg;
    int v, ok = 1;

    for (v = 0; v < FLDI_PSK_VARIANT_COUNT; v++) {
        fldi_psk_t *m;
        int bspan, cspan, ispan, espan, i, n, total = 0;
        float *out;
        int cap;

        fldi_psk_default_config(&cfg);
        cfg.variant = (fldi_psk_variant_t)v;
        m = fldi_psk_alloc(&cfg);
        if (m == NULL) {
            ok = 0;
            continue;
        }
        bspan = fldi_psk_tx_begin_span(m);
        cspan = fldi_psk_tx_char_span(m);
        ispan = fldi_psk_tx_idle_span(m);
        espan = fldi_psk_tx_end_span(m);
        if (bspan <= 0 || cspan <= 0 || ispan <= 0 ||
            espan <= 0) {
            ok = 0;
            fldi_psk_free(m);
            continue;
        }
        cap = bspan + 8 * cspan + 2 * ispan + espan;
        out = (float *)malloc((size_t)cap * sizeof(*out));
        if (out == NULL) {
            ok = 0;
            fldi_psk_free(m);
            continue;
        }
        n = fldi_psk_tx_begin(m, out + total, cap - total);
        if (n < 0 || n > bspan)
            ok = 0;
        else
            total += n;
        for (i = 0; i < 8 && ok; i++) {
            static const unsigned char spanbytes[8] =
                { 'A', 'e', ' ', 0x01, 0xff, 0x00, 'Z', '?' };

            n = fldi_psk_tx_putc(m, spanbytes[i],
                out + total, cap - total);
            if (n < 0 || n > cspan)
                ok = 0;
            else
                total += n;
        }
        for (i = 0; i < 2 && ok; i++) {
            n = fldi_psk_tx_idle(m, out + total, cap - total);
            if (n < 0 || n > ispan)
                ok = 0;
            else
                total += n;
        }
        n = fldi_psk_tx_end(m, out + total, cap - total);
        if (n < 0 || n > espan || total + n > cap)
            ok = 0;
        if (fldi_psk_rx_max_chars(m, 8000) !=
            8000 / 256 * 1 + 16 && v == FLDI_PSK_PSK31)
            ok = 0;
        free(out);
        fldi_psk_free(m);
    }
    check("span-all", ok);
}

static void test_reset_apply(void)
{
    fldi_psk_config_t cfg, alt;
    fldi_psk_t *m;
    char t1[4096], t2[4096];
    int n1, n2;

    fldi_psk_default_config(&cfg);
    cfg.afc_on = 0;
    m = fldi_psk_alloc(&cfg);
    if (m == NULL) {
        check("reset-apply-setup", 0);
        return;
    }
    memset(t1, 0, sizeof(t1));
    memset(t2, 0, sizeof(t2));
    n1 = feed_rx(m, psk_tx_def, psk_tx_def_n, t1,
        (int)sizeof(t1));
    fldi_psk_reset_rx(m);
    n2 = feed_rx(m, psk_tx_def, psk_tx_def_n, t2,
        (int)sizeof(t2));
    check("reset-determinism", n1 == 24 && n2 == 24 &&
        memcmp(t1, t2, 24) == 0);
    fldi_psk_default_config(&alt);
    alt.variant = FLDI_PSK_QPSK31;
    alt.afc_on = 0;
    check("apply-ok", fldi_psk_apply_config(m, &alt) == 0);
    memset(t1, 0, sizeof(t1));
    n1 = feed_rx(m, psk_tx_qpsk, psk_tx_qpsk_n, t1,
        (int)sizeof(t1));
    check("apply-rx", n1 == psk_rx_qpsk_n &&
        memcmp(t1, psk_rx_qpsk, (size_t)n1) == 0);
    fldi_psk_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_def.wav",
            psk_tx_def_rate, &psk_tx_def, &psk_tx_def_n) != 0) {
        printf("cannot load psk_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_qpsk.wav",
            psk_tx_qpsk_rate, &psk_tx_qpsk, &psk_tx_qpsk_n) != 0) {
        printf("cannot load psk_tx_qpsk.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_r.wav",
            psk_tx_r_rate, &psk_tx_r, &psk_tx_r_n) != 0) {
        printf("cannot load psk_tx_r.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_8f.wav",
            psk_tx_8f_rate, &psk_tx_8f, &psk_tx_8f_n) != 0) {
        printf("cannot load psk_tx_8f.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_rev.wav",
            psk_tx_rev_rate, &psk_tx_rev, &psk_tx_rev_n) != 0) {
        printf("cannot load psk_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_idle.wav",
            psk_tx_idle_rate, &psk_tx_idle, &psk_tx_idle_n) != 0) {
        printf("cannot load psk_tx_idle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_ridle.wav",
            psk_tx_ridle_rate, &psk_tx_ridle, &psk_tx_ridle_n) != 0) {
        printf("cannot load psk_tx_ridle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_mc.wav",
            psk_tx_mc_rate, &psk_tx_mc, &psk_tx_mc_n) != 0) {
        printf("cannot load psk_tx_mc.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_ofdm.wav",
            psk_tx_ofdm_rate, &psk_tx_ofdm, &psk_tx_ofdm_n) != 0) {
        printf("cannot load psk_tx_ofdm.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "psk_tx_ofdm5f.wav",
            psk_tx_ofdm5f_rate, &psk_tx_ofdm5f, &psk_tx_ofdm5f_n) != 0) {
        printf("cannot load psk_tx_ofdm5f.wav: %s\n",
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
    test_sweep();
    test_spans();
    test_reset_apply();
    if (fails == 0)
        printf("psk: all ok\n");
    else
        printf("psk: %d FAILURES\n", fails);
    return fails != 0;
}
