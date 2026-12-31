/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/thor.h>

#include "vectors/thor_meta.inc"
#include "wav.h"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *thor_tx_def;
static int thor_tx_def_n;
static int16_t *thor_tx_alt;
static int thor_tx_alt_n;
static int16_t *thor_tx_rev;
static int thor_tx_rev_n;
static int16_t *thor_tx_idle;
static int thor_tx_idle_n;
static int16_t *thor_tx_ms0;
static int thor_tx_ms0_n;
static int16_t *thor_tx_ms4;
static int thor_tx_ms4_n;
static int16_t *thor_tx_ms5;
static int thor_tx_ms5_n;
static int16_t *thor_tx_ms8;
static int thor_tx_ms8_n;
static int16_t *thor_tx_ms11;
static int thor_tx_ms11_n;
static int16_t *thor_tx_ms16;
static int thor_tx_ms16_n;
static int16_t *thor_tx_ms22;
static int thor_tx_ms22_n;
static int16_t *thor_tx_ms25;
static int thor_tx_ms25_n;
static int16_t *thor_tx_ms51;
static int thor_tx_ms51_n;
static int16_t *thor_tx_ms52;
static int thor_tx_ms52_n;
static int16_t *thor_tx_ms100;
static int thor_tx_ms100_n;

static int fails = 0;

static void check(const char *tag, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", tag);
        fails++;
    }
}

static int contains(const char *hay, int haylen, const char *needle,
    int needlelen)
{
    int i;

    if (needlelen > haylen)
        return 0;
    for (i = 0; i + needlelen <= haylen; i++) {
        if (memcmp(hay + i, needle, (size_t)needlelen) == 0)
            return 1;
    }
    return 0;
}

static void test_config(void)
{
    fldi_thor_config_t cfg, bad;
    fldi_thor_t *m;

    fldi_thor_default_config(&cfg);
    check("cfg-default",
        cfg.mode == FLDI_THOR_16 && cfg.center_hz == 1500.0f &&
        cfg.reverse == 0 && cfg.slowcpu == 1 && cfg.filter == 1 &&
        cfg.filter_bw == 2.0 && cfg.cwi == 0.0 &&
        cfg.soft_symbols == 1 && cfg.soft_bits == 1 &&
        cfg.preamble == 1 && cfg.txlevel_db == -3.0f &&
        cfg.secondary_text == NULL && cfg.squelch_on == 0 &&
        cfg.squelch_level == 5.0);
    check("cfg-rates",
        fldi_thor_native_rate(FLDI_THOR_MICRO) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_4) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_5) == 11025 &&
        fldi_thor_native_rate(FLDI_THOR_8) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_11) == 11025 &&
        fldi_thor_native_rate(FLDI_THOR_16) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_22) == 11025 &&
        fldi_thor_native_rate(FLDI_THOR_25X4) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_50X1) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_50X2) == 8000 &&
        fldi_thor_native_rate(FLDI_THOR_100) == 8000 &&
        fldi_thor_native_rate((fldi_thor_mode_t)11) == -1);
    m = fldi_thor_alloc(NULL);
    check("cfg-alloc-null", m != NULL);
    fldi_thor_free(m);
    fldi_thor_free(NULL);
    bad = cfg;
    bad.mode = (fldi_thor_mode_t)11;
    check("cfg-bad-mode", fldi_thor_alloc(&bad) == NULL);
    bad = cfg;
    bad.center_hz = 0.0f;
    check("cfg-bad-center", fldi_thor_alloc(&bad) == NULL);
    bad = cfg;
    bad.filter_bw = NAN;
    check("cfg-bad-bw", fldi_thor_alloc(&bad) == NULL);
    bad = cfg;
    bad.txlevel_db = (float)INFINITY;
    check("cfg-bad-txlevel", fldi_thor_alloc(&bad) == NULL);
    bad = cfg;
    bad.squelch_level = NAN;
    check("cfg-bad-sql", fldi_thor_alloc(&bad) == NULL);
    m = fldi_thor_alloc(&cfg);
    check("cfg-alloc", m != NULL);
    if (m != NULL) {
        bad = cfg;
        bad.mode = (fldi_thor_mode_t)11;
        check("cfg-apply-bad",
            fldi_thor_apply_config(m, &bad) != 0);
        check("cfg-apply-null",
            fldi_thor_apply_config(NULL, &cfg) != 0 &&
            fldi_thor_apply_config(m, NULL) != 0);
        check("cfg-still-default",
            fldi_thor_apply_config(m, &cfg) == 0);
        fldi_thor_free(m);
    }
    check("cfg-max-null",
        fldi_thor_rx_max_chars(NULL, 10) == -1 &&
        fldi_thor_tx_begin_span(NULL) == -1 &&
        fldi_thor_tx_char_span(NULL) == -1 &&
        fldi_thor_tx_idle_span(NULL) == -1 &&
        fldi_thor_tx_end_span(NULL) == -1);
}

static void check_tx(const char *tag, fldi_thor_config_t *cfg,
    const unsigned char *msg, int msglen, int idle_n,
    const int16_t *vec, int txn)
{
    fldi_thor_t *m = fldi_thor_alloc(cfg);
    float *out;
    int cap, n, total = 0, i;
    double worst = 0.0;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    cap = fldi_thor_tx_begin_span(m) +
        fldi_thor_tx_char_span(m) * (msglen + 1) +
        fldi_thor_tx_idle_span(m) * (idle_n + 1) +
        fldi_thor_tx_end_span(m);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    if (out == NULL) {
        check(tag, 0);
        fldi_thor_free(m);
        return;
    }
    n = fldi_thor_tx_begin(m, out + total, cap - total);
    total += n;
    for (i = 0; i < msglen && n >= 0; i++) {
        n = fldi_thor_tx_putc(m, msg[i], out + total,
            cap - total);
        if (n >= 0)
            total += n;
    }
    for (i = 0; i < idle_n && n >= 0; i++) {
        n = fldi_thor_tx_idle(m, out + total, cap - total);
        if (n >= 0)
            total += n;
    }
    if (n >= 0) {
        n = fldi_thor_tx_end(m, out + total, cap - total);
        if (n >= 0)
            total += n;
    }
    if (total == txn) {
        for (i = 0; i < total; i++) {
            double d =
                fabs((double)out[i] - (double)vec[i] / 32768.0);

            if (d > worst)
                worst = d;
        }
    }
    if (total == txn && worst <= 1e-4) {
        check(tag, 1);
    } else {
        check(tag, 0);
        printf("%s got %d want %d worst %.3e\n", tag, total, txn,
            worst);
    }
    free(out);
    fldi_thor_free(m);
}

static void test_tx(void)
{
    static const unsigned char msg[] = "QUICK BROWN FOX 123?";
    static const unsigned char msg11[] = "VVV QUICK BROWN FOX 123?";
    static const unsigned char msga[] = "A";
    fldi_thor_config_t cfg;

    fldi_thor_default_config(&cfg);
    check_tx("tx-def", &cfg, msg, (int)sizeof(msg) - 1, 0,
        thor_tx_def, thor_tx_def_txn);
    fldi_thor_default_config(&cfg);
    cfg.mode = FLDI_THOR_11;
    check_tx("tx-alt", &cfg, msg11, (int)sizeof(msg11) - 1, 0,
        thor_tx_alt, thor_tx_alt_txn);
    fldi_thor_default_config(&cfg);
    cfg.reverse = 1;
    check_tx("tx-rev", &cfg, msg, (int)sizeof(msg) - 1, 0,
        thor_tx_rev, thor_tx_rev_txn);
    fldi_thor_default_config(&cfg);
    check_tx("tx-idle", &cfg, msga, (int)sizeof(msga) - 1, 2,
        thor_tx_idle, thor_tx_idle_txn);
}

static void test_tx_multi(void)
{
    static const unsigned char msge[] = "E";
    const struct {
        const char *tag;
        fldi_thor_mode_t mode;
        const int16_t *vec;
        int txn;
    } cases[] = {
        { "tx-ms0", FLDI_THOR_MICRO, thor_tx_ms0,
            thor_tx_ms0_txn },
        { "tx-ms4", FLDI_THOR_4, thor_tx_ms4,
            thor_tx_ms4_txn },
        { "tx-ms5", FLDI_THOR_5, thor_tx_ms5,
            thor_tx_ms5_txn },
        { "tx-ms8", FLDI_THOR_8, thor_tx_ms8,
            thor_tx_ms8_txn },
        { "tx-ms11", FLDI_THOR_11, thor_tx_ms11,
            thor_tx_ms11_txn },
        { "tx-ms16", FLDI_THOR_16, thor_tx_ms16,
            thor_tx_ms16_txn },
        { "tx-ms22", FLDI_THOR_22, thor_tx_ms22,
            thor_tx_ms22_txn },
        { "tx-ms25", FLDI_THOR_25X4, thor_tx_ms25,
            thor_tx_ms25_txn },
        { "tx-ms51", FLDI_THOR_50X1, thor_tx_ms51,
            thor_tx_ms51_txn },
        { "tx-ms52", FLDI_THOR_50X2, thor_tx_ms52,
            thor_tx_ms52_txn },
        { "tx-ms100", FLDI_THOR_100, thor_tx_ms100,
            thor_tx_ms100_txn },
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        fldi_thor_config_t cfg;

        fldi_thor_default_config(&cfg);
        cfg.mode = cases[i].mode;
        check_tx(cases[i].tag, &cfg, msge, (int)sizeof(msge) - 1,
            0, cases[i].vec, cases[i].txn);
    }
}

static void check_rx(const char *tag, fldi_thor_config_t *cfg,
    const int16_t *vec, int veclen, const char *expect_pri,
    int pri_min, int pri_max, const char *expect_sec,
    int sec_min, int sec_max)
{
    fldi_thor_t *m = fldi_thor_alloc(cfg);
    char pri[1024], sec[1024];
    int npri = 0, nsec = 0, pos = 0, ok = 1;

    if (m == NULL) {
        check(tag, 0);
        return;
    }
    memset(pri, 0, sizeof(pri));
    memset(sec, 0, sizeof(sec));
    while (pos < veclen) {
        int len = veclen - pos > 512 ? 512 : veclen - pos;
        float chunk[512];
        int i, got, sgot;

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        got = fldi_thor_rx_feed(m, chunk, len, pri + npri,
            (int)sizeof(pri) - npri, sec + nsec,
            (int)sizeof(sec) - nsec, &sgot);
        if (got < 0) {
            ok = 0;
            break;
        }
        npri += got;
        nsec += sgot;
        pos += len;
    }
    if (npri < pri_min || npri > pri_max)
        ok = 0;
    if (nsec < sec_min || nsec > sec_max)
        ok = 0;
    if (expect_pri != NULL && !contains(pri, npri, expect_pri,
        (int)strlen(expect_pri)))
        ok = 0;
    if (expect_sec != NULL && !contains(sec, nsec, expect_sec,
        (int)strlen(expect_sec)))
        ok = 0;
    if (ok) {
        check(tag, 1);
    } else {
        int i;

        check(tag, 0);
        printf("%s got %d chars sec %d: [", tag, npri, nsec);
        for (i = 0; i < npri; i++)
            printf("%02x ", (unsigned char)pri[i]);
        printf("] sec [");
        for (i = 0; i < nsec; i++)
            printf("%02x ", (unsigned char)sec[i]);
        printf("]\n");
    }
    fldi_thor_free(m);
}

static void test_rx(void)
{
    static const char frame[] =
        "\002\rQUICK BROWN FOX 123?\r\004";
    static const char frame11[] =
        "\002\rVVV QUICK BROWN FOX 123?\r\004";
    static const char framehard[] = "\002\rQUICK BROWN FOX 123?\r";
    static const char framea[] = "\002\rA\r\004";
    static const char core[] = "QUICK BROWN FOX";
    fldi_thor_config_t cfg;

    fldi_thor_default_config(&cfg);
    check_rx("rx-def", &cfg, thor_tx_def, thor_tx_def_n, frame,
        40, 65, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.mode = FLDI_THOR_11;
    check_rx("rx-alt", &cfg, thor_tx_alt, thor_tx_alt_n, frame11,
        45, 70, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.reverse = 1;
    check_rx("rx-rev", &cfg, thor_tx_rev, thor_tx_rev_n, frame,
        40, 65, NULL, 0, 5);
    fldi_thor_default_config(&cfg);
    check_rx("rx-idle", &cfg, thor_tx_idle, thor_tx_idle_n,
        framea, 10, 65, "fl", 2, 4);
    fldi_thor_default_config(&cfg);
    cfg.soft_symbols = 0;
    cfg.soft_bits = 0;
    check_rx("rx-hard", &cfg, thor_tx_def, thor_tx_def_n,
        framehard, 25, 45, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.soft_bits = 0;
    check_rx("rx-mixA", &cfg, thor_tx_def, thor_tx_def_n,
        framehard, 38, 58, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.soft_symbols = 0;
    check_rx("rx-mixB", &cfg, thor_tx_def, thor_tx_def_n, frame,
        20, 38, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.filter = 0;
    check_rx("rx-nofilt", &cfg, thor_tx_def, thor_tx_def_n,
        frame, 40, 60, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.slowcpu = 0;
    check_rx("rx-fast", &cfg, thor_tx_def, thor_tx_def_n, frame,
        43, 63, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.preamble = 0;
    check_rx("rx-nopre", &cfg, thor_tx_def, thor_tx_def_n, frame,
        40, 60, NULL, 0, 2);
    fldi_thor_default_config(&cfg);
    cfg.squelch_on = 1;
    cfg.squelch_level = 100.0;
    check_rx("rx-sql", &cfg, thor_tx_def, thor_tx_def_n, core,
        15, 30, NULL, 0, 2);
}

static void test_rx_multi(void)
{
    static const char framee[] = "\002\rE\r";
    static const char framemicro[] = "\rE\r";
    const struct {
        const char *tag;
        fldi_thor_mode_t mode;
        const int16_t *vec;
        int veclen;
        const char *expect;
        int lo;
        int hi;
    } cases[] = {
        { "rx-ms0", FLDI_THOR_MICRO, thor_tx_ms0, thor_tx_ms0_n,
            framemicro, 25, 45 },
        { "rx-ms4", FLDI_THOR_4, thor_tx_ms4, thor_tx_ms4_n,
            framee, 15, 35 },
        { "rx-ms5", FLDI_THOR_5, thor_tx_ms5, thor_tx_ms5_n,
            framee, 12, 28 },
        { "rx-ms8", FLDI_THOR_8, thor_tx_ms8, thor_tx_ms8_n,
            framee, 28, 45 },
        { "rx-ms11", FLDI_THOR_11, thor_tx_ms11, thor_tx_ms11_n,
            framee, 10, 40 },
        { "rx-ms16", FLDI_THOR_16, thor_tx_ms16, thor_tx_ms16_n,
            framee, 15, 35 },
        { "rx-ms22", FLDI_THOR_22, thor_tx_ms22, thor_tx_ms22_n,
            framee, 42, 66 },
        { "rx-ms25", FLDI_THOR_25X4, thor_tx_ms25, thor_tx_ms25_n,
            framee, 100, 145 },
        { "rx-ms51", FLDI_THOR_50X1, thor_tx_ms51, thor_tx_ms51_n,
            framee, 36, 56 },
        { "rx-ms52", FLDI_THOR_50X2, thor_tx_ms52, thor_tx_ms52_n,
            framee, 100, 160 },
        { "rx-ms100", FLDI_THOR_100, thor_tx_ms100,
            thor_tx_ms100_n, framee, 38, 56 },
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        fldi_thor_config_t cfg;

        fldi_thor_default_config(&cfg);
        cfg.mode = cases[i].mode;
        check_rx(cases[i].tag, &cfg, cases[i].vec,
            cases[i].veclen, cases[i].expect, cases[i].lo,
            cases[i].hi, NULL, 0, 14);
    }
}

static void test_spans(void)
{
    fldi_thor_config_t cfg;
    fldi_thor_t *m;
    float *out;
    int cap = 3000000, i, n, total = 0, span;

    fldi_thor_default_config(&cfg);
    cfg.mode = FLDI_THOR_MICRO;
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_thor_alloc(&cfg);
    if (out == NULL || m == NULL) {
        check("span-setup", 0);
        free(out);
        fldi_thor_free(m);
        return;
    }
    span = fldi_thor_tx_begin_span(m) +
        256 * fldi_thor_tx_char_span(m) +
        4 * fldi_thor_tx_idle_span(m) +
        fldi_thor_tx_end_span(m);
    n = fldi_thor_tx_begin(m, out + total, cap - total);
    total += n;
    for (i = 0; i < 256; i++) {
        n = fldi_thor_tx_putc(m, i, out + total, cap - total);
        total += n;
    }
    for (i = 0; i < 4; i++) {
        n = fldi_thor_tx_idle(m, out + total, cap - total);
        total += n;
    }
    n = fldi_thor_tx_end(m, out + total, cap - total);
    total += n;
    check("span-total", total >= 0 && total <= span &&
        total <= cap);
    check("span-rx",
        fldi_thor_rx_max_chars(m, 8000) == 8000 / 4000 + 3 &&
        fldi_thor_rx_max_chars(m, -1) == -1);
    free(out);
    fldi_thor_free(m);
}

static void test_secondary(void)
{
    fldi_thor_config_t cfg;
    fldi_thor_t *m;
    float *out;
    int cap = 200000;

    fldi_thor_default_config(&cfg);
    cfg.secondary_text = "AB";
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_thor_alloc(&cfg);
    if (out == NULL || m == NULL) {
        check("sec-setup", 0);
        free(out);
        fldi_thor_free(m);
        return;
    }
    /* Fresh contexts render identical idle audio, and
     * successive idle slots cycle the secondary text. */
    {
        fldi_thor_t *fresh;
        float *idle1 = out;
        float *idle2 = out + 20000;
        float *idle3 = out + 40000;
        int n1, n2, n3;

        fldi_thor_tx_begin(m, out + 60000, cap - 60000);
        n1 = fldi_thor_tx_idle(m, idle1, 20000);
        n2 = fldi_thor_tx_idle(m, idle2, 20000);
        fresh = fldi_thor_alloc(&cfg);
        if (fresh == NULL) {
            check("sec-determinism", 0);
        } else {
            fldi_thor_tx_begin(fresh, out + 60000,
                cap - 60000);
            n3 = fldi_thor_tx_idle(fresh, idle3, 20000);
            check("sec-determinism", n1 > 0 && n1 == n3 &&
                memcmp(idle1, idle3,
                (size_t)n1 * sizeof(*idle1)) == 0);
            fldi_thor_free(fresh);
        }
        check("sec-cycle", n1 > 0 && n1 == n2 &&
            memcmp(idle1, idle2, (size_t)n1 * sizeof(*idle1)) !=
            0);
    }
    fldi_thor_free(m);
    fldi_thor_default_config(&cfg);
    cfg.secondary_text = "";
    m = fldi_thor_alloc(&cfg);
    if (m == NULL) {
        check("sec-fallback", 0);
    } else {
        fldi_thor_t *dflt;
        float a[40000], b[40000];
        int na, nb;

        fldi_thor_default_config(&cfg);
        dflt = fldi_thor_alloc(&cfg);
        fldi_thor_tx_begin(m, a, (int)sizeof(a) / 4);
        na = fldi_thor_tx_idle(m, a, (int)sizeof(a) / 4);
        fldi_thor_tx_begin(dflt, b, (int)sizeof(b) / 4);
        nb = fldi_thor_tx_idle(dflt, b, (int)sizeof(b) / 4);
        check("sec-fallback", na > 0 && na == nb &&
            memcmp(a, b, (size_t)na * sizeof(*a)) == 0);
        fldi_thor_free(dflt);
        fldi_thor_free(m);
    }
    free(out);
}

static void test_loopback_one(const char *tag,
    fldi_thor_config_t *cfg, int symlen, const char *msg,
    const char *expect)
{
    fldi_thor_t *tx, *rx;
    float *audio;
    int cap = 600000, txn, total, pos, msglen;
    char pri[1024], sec[1024];
    int npri = 0, nsec = 0, i, n;

    tx = fldi_thor_alloc(cfg);
    rx = fldi_thor_alloc(cfg);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    if (tx == NULL || rx == NULL || audio == NULL) {
        check(tag, 0);
        fldi_thor_free(tx);
        fldi_thor_free(rx);
        free(audio);
        return;
    }
    msglen = (int)strlen(msg);
    txn = fldi_thor_tx_begin(tx, audio, cap - 150 * symlen);
    for (i = 0; i < msglen && txn >= 0; i++) {
        n = fldi_thor_tx_putc(tx, (unsigned char)msg[i],
            audio + txn, cap - 150 * symlen - txn);
        if (n >= 0)
            txn += n;
        else
            txn = -1;
    }
    if (txn >= 0) {
        n = fldi_thor_tx_end(tx, audio + txn,
            cap - 150 * symlen - txn);
        if (n >= 0)
            txn += n;
        else
            txn = -1;
    }
    if (txn < 0) {
        check(tag, 0);
        fldi_thor_free(tx);
        fldi_thor_free(rx);
        free(audio);
        return;
    }
    memset(audio + txn, 0,
        (size_t)(150 * symlen) * sizeof(*audio));
    total = txn + 150 * symlen;
    pos = 0;
    memset(pri, 0, sizeof(pri));
    memset(sec, 0, sizeof(sec));
    while (pos < total) {
        int len = total - pos > 512 ? 512 : total - pos;
        int got, sgot;

        got = fldi_thor_rx_feed(rx, audio + pos, len, pri + npri,
            (int)sizeof(pri) - npri, sec + nsec,
            (int)sizeof(sec) - nsec, &sgot);
        if (got < 0)
            break;
        npri += got;
        nsec += sgot;
        pos += len;
    }
    check(tag,
        pos == total &&
        contains(pri, npri, expect, (int)strlen(expect)));
    fldi_thor_free(tx);
    fldi_thor_free(rx);
    free(audio);
}

static void test_loopback(void)
{
    fldi_thor_config_t cfg;

    fldi_thor_default_config(&cfg);
    test_loopback_one("loop-16", &cfg, 512, "HELLO THOR 789?",
        "HELLO THOR 789?");
    fldi_thor_default_config(&cfg);
    cfg.mode = FLDI_THOR_100;
    test_loopback_one("loop-100", &cfg, 80, "HELLO THOR 789?",
        "HELLO THOR 789?");
}

static void test_errors(void)
{
    fldi_thor_config_t cfg;
    fldi_thor_t *m;
    float out[16], samples[16];
    char text[16], sec[16];
    int sec_n;

    fldi_thor_default_config(&cfg);
    m = fldi_thor_alloc(&cfg);
    check("err-setup", m != NULL);
    if (m == NULL)
        return;
    check("err-tx-null",
        fldi_thor_tx_begin(NULL, out, 16) == -1 &&
        fldi_thor_tx_begin(m, NULL, 16) == -1 &&
        fldi_thor_tx_begin(m, out, -1) == -1 &&
        fldi_thor_tx_putc(NULL, 'A', out, 16) == -1 &&
        fldi_thor_tx_putc(m, -1, out, 16) == -1 &&
        fldi_thor_tx_putc(m, 256, out, 16) == -1 &&
        fldi_thor_tx_idle(NULL, out, 16) == -1 &&
        fldi_thor_tx_end(NULL, out, 16) == -1);
    check("err-tx-trunc",
        fldi_thor_tx_begin(m, out, 4) == -2 &&
        fldi_thor_tx_putc(m, 'A', out, 4) == -2 &&
        fldi_thor_tx_idle(m, out, 4) == -2 &&
        fldi_thor_tx_end(m, out, 4) == -2);
    fldi_thor_reset_rx(NULL);
    check("err-rx-null",
        fldi_thor_rx_feed(NULL, samples, 16, text, 16, sec, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, NULL, 16, text, 16, sec, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, samples, -1, text, 16, sec, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, samples, 16, NULL, 16, sec, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, samples, 16, text, -1, sec, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, samples, 16, text, 16, sec, 16,
        NULL) == -1 &&
        fldi_thor_rx_feed(m, samples, 16, text, 16, NULL, 16,
        &sec_n) == -1 &&
        fldi_thor_rx_feed(m, samples, 16, text, 16, sec, -1,
        &sec_n) == -1);
    check("err-rx-discard",
        fldi_thor_rx_feed(m, samples, 0, text, 16, NULL, 0,
        NULL) == 0);
    fldi_thor_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_def.wav",
            thor_tx_def_rate, &thor_tx_def, &thor_tx_def_n) != 0) {
        printf("cannot load thor_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_alt.wav",
            thor_tx_alt_rate, &thor_tx_alt, &thor_tx_alt_n) != 0) {
        printf("cannot load thor_tx_alt.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_rev.wav",
            thor_tx_rev_rate, &thor_tx_rev, &thor_tx_rev_n) != 0) {
        printf("cannot load thor_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_idle.wav",
            thor_tx_idle_rate, &thor_tx_idle, &thor_tx_idle_n) != 0) {
        printf("cannot load thor_tx_idle.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms0.wav",
            thor_tx_ms0_rate, &thor_tx_ms0, &thor_tx_ms0_n) != 0) {
        printf("cannot load thor_tx_ms0.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms4.wav",
            thor_tx_ms4_rate, &thor_tx_ms4, &thor_tx_ms4_n) != 0) {
        printf("cannot load thor_tx_ms4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms5.wav",
            thor_tx_ms5_rate, &thor_tx_ms5, &thor_tx_ms5_n) != 0) {
        printf("cannot load thor_tx_ms5.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms8.wav",
            thor_tx_ms8_rate, &thor_tx_ms8, &thor_tx_ms8_n) != 0) {
        printf("cannot load thor_tx_ms8.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms11.wav",
            thor_tx_ms11_rate, &thor_tx_ms11, &thor_tx_ms11_n) != 0) {
        printf("cannot load thor_tx_ms11.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms16.wav",
            thor_tx_ms16_rate, &thor_tx_ms16, &thor_tx_ms16_n) != 0) {
        printf("cannot load thor_tx_ms16.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms22.wav",
            thor_tx_ms22_rate, &thor_tx_ms22, &thor_tx_ms22_n) != 0) {
        printf("cannot load thor_tx_ms22.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms25.wav",
            thor_tx_ms25_rate, &thor_tx_ms25, &thor_tx_ms25_n) != 0) {
        printf("cannot load thor_tx_ms25.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms51.wav",
            thor_tx_ms51_rate, &thor_tx_ms51, &thor_tx_ms51_n) != 0) {
        printf("cannot load thor_tx_ms51.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms52.wav",
            thor_tx_ms52_rate, &thor_tx_ms52, &thor_tx_ms52_n) != 0) {
        printf("cannot load thor_tx_ms52.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "thor_tx_ms100.wav",
            thor_tx_ms100_rate, &thor_tx_ms100, &thor_tx_ms100_n) != 0) {
        printf("cannot load thor_tx_ms100.wav: %s\n",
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
    test_tx_multi();
    test_rx();
    test_rx_multi();
    test_spans();
    test_secondary();
    test_loopback();
    test_errors();
    if (fails == 0)
        printf("thor: all passed\n");
    return fails != 0;
}
