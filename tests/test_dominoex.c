#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/dominoex.h>

#include "vectors/dominoex_meta.inc"
#include "wav.h"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *dom_tx_def;
static int dom_tx_def_n;
static int16_t *dom_tx_alt;
static int dom_tx_alt_n;
static int16_t *dom_tx_ms4;
static int dom_tx_ms4_n;
static int16_t *dom_tx_ms5;
static int dom_tx_ms5_n;
static int16_t *dom_tx_ms8;
static int dom_tx_ms8_n;
static int16_t *dom_tx_ms11;
static int dom_tx_ms11_n;
static int16_t *dom_tx_ms16;
static int dom_tx_ms16_n;
static int16_t *dom_tx_ms22;
static int dom_tx_ms22_n;
static int16_t *dom_tx_ms44;
static int dom_tx_ms44_n;
static int16_t *dom_tx_ms88;
static int dom_tx_ms88_n;
static int16_t *dom_tx_ms0;
static int dom_tx_ms0_n;

#define TEST_TOL 1e-4f

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static int tx_text(fldi_dominoex_t *m, const char *text, float *out,
    int cap)
{
    int i, n, total = 0;

    n = fldi_dominoex_tx_begin(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    for (i = 0; text[i] != '\0'; i++) {
        n = fldi_dominoex_tx_putc(m, (unsigned char)text[i],
            out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_dominoex_tx_end(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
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

static int rx_audio(fldi_dominoex_t *m, const int16_t *vec, int n,
    char *text, int cap, char *sec, int sec_cap, int *sec_n)
{
    int pos = 0, total = 0, stotal = 0, got, sgot;
    float *chunk = (float *)malloc(511 * sizeof(*chunk));

    if (chunk == NULL)
        return -1;
    while (pos < n) {
        int len = n - pos > 511 ? 511 : n - pos;
        int i;

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        got = fldi_dominoex_rx_feed(m, chunk, len, text + total,
            cap - total, sec + stotal, sec_cap - stotal, &sgot);
        if (got < 0) {
            free(chunk);
            return -1;
        }
        total += got;
        stotal += sgot;
        pos += len;
    }
    free(chunk);
    *sec_n = stotal;
    return total;
}

/* Phased receive: the first warm samples cover cold-start
 * acquisition and the samples past tail cover the trailing
 * tone-to-silence transition. Both edges decode near-tie
 * symbol decisions that float rounding below 1e-7 flips, so
 * only the middle output pins oracle behavior. The tail cut
 * sits one symbol past the transmit end so the boundary
 * tick, whose window holds only transmit audio, stays in
 * the middle. */
static void check_rx(const char *tag, fldi_dominoex_t *m,
    const int16_t *vec, int warm, int tail, int n,
    const char *expect_pri, const char *expect_sec, int expect_sec_n)
{
    char text[1024];
    char sec[1024];
    char drop[1024];
    char dropsec[1024];
    int sec_n = -1;
    int dummy = 0;
    int nchars;

    memset(text, 0, sizeof(text));
    memset(sec, 0, sizeof(sec));
    if (rx_audio(m, vec, warm, drop, (int)sizeof(drop) - 1, dropsec,
        (int)sizeof(dropsec) - 1, &dummy) < 0) {
        check(tag, 0);
        return;
    }
    nchars = rx_audio(m, vec + warm, tail - warm, text,
        (int)sizeof(text) - 1, sec, (int)sizeof(sec) - 1, &sec_n);
    if (nchars < 0) {
        check(tag, 0);
        return;
    }
    if (rx_audio(m, vec + tail, n - tail, drop, (int)sizeof(drop) - 1,
        dropsec, (int)sizeof(dropsec) - 1, &dummy) < 0) {
        check(tag, 0);
        return;
    }
    if (nchars == (int)strlen(expect_pri) &&
        memcmp(text, expect_pri, (size_t)nchars) == 0 &&
        sec_n == expect_sec_n &&
        memcmp(sec, expect_sec, (size_t)sec_n) == 0) {
        check(tag, 1);
        return;
    }
    check(tag, 0);
    {
        int i;

        printf("%s got %d chars sec %d: [", tag, nchars, sec_n);
        for (i = 0; i < nchars; i++)
            printf("%02x ", (unsigned char)text[i]);
        printf("] sec [");
        for (i = 0; i < sec_n; i++)
            printf("%02x ", (unsigned char)sec[i]);
        printf("]\n");
    }
}

static void test_config(void)
{
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;

    fldi_dominoex_default_config(&cfg);
    check("cfg-default",
        cfg.mode == FLDI_DOMINOEX_11 && cfg.center_hz == 1500.0f &&
        cfg.reverse == 0 && cfg.fec == 0 && cfg.filter == 1 &&
        cfg.filter_bw == 2.0 && cfg.cwi == 0.0 &&
        cfg.slowcpu == 0 && cfg.txlevel_db == -3.0f &&
        cfg.secondary_text == NULL && cfg.squelch_open == 1);
    check("rate-micro",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_MICRO) == 8000);
    check("rate-4", fldi_dominoex_native_rate(FLDI_DOMINOEX_4) == 8000);
    check("rate-5",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_5) == 11025);
    check("rate-8", fldi_dominoex_native_rate(FLDI_DOMINOEX_8) == 8000);
    check("rate-11",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_11) == 11025);
    check("rate-16",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_16) == 8000);
    check("rate-22",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_22) == 11025);
    check("rate-44",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_44) == 11025);
    check("rate-88",
        fldi_dominoex_native_rate(FLDI_DOMINOEX_88) == 11025);
    check("rate-bad", fldi_dominoex_native_rate(
        (fldi_dominoex_mode_t)99) == -1);
    m = fldi_dominoex_alloc(NULL);
    check("cfg-alloc", m != NULL);
    if (m == NULL)
        return;
    cfg.mode = (fldi_dominoex_mode_t)99;
    check("cfg-bad-mode", fldi_dominoex_apply_config(m, &cfg) != 0);
    fldi_dominoex_default_config(&cfg);
    cfg.center_hz = 0.0f;
    check("cfg-bad-center", fldi_dominoex_apply_config(m, &cfg) != 0);
    fldi_dominoex_default_config(&cfg);
    cfg.filter_bw = HUGE_VAL;
    check("cfg-bad-bw", fldi_dominoex_apply_config(m, &cfg) != 0);
    fldi_dominoex_default_config(&cfg);
    check("cfg-apply-null", fldi_dominoex_apply_config(NULL, &cfg) != 0);
    check("cfg-apply-nullcfg", fldi_dominoex_apply_config(m, NULL) != 0);
    check("cfg-still-def",
        fldi_dominoex_tx_char_span(m) == 3 * 1024);
    fldi_dominoex_free(m);
    fldi_dominoex_free(NULL);
}

static void test_tx(void)
{
    static const char *msg = "VVV QUICK BROWN FOX 123?";
    static const char *fecmsg =
        "VVV QUICK BROWN FOX 123?                ";
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;
    float *out;
    int cap = 300000, n;

    fldi_dominoex_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_dominoex_alloc(&cfg);
    check("tx-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL)
        return;
    n = tx_text(m, msg, out, cap);
    if (n != dom_tx_def_txn)
        printf("tx-def count got %d want %d\n", n, dom_tx_def_txn);
    check("tx-def-count", n == dom_tx_def_txn);
    if (n == dom_tx_def_txn) {
        float worst = max_abs_diff(out, dom_tx_def, n);

        printf("tx-def max diff vs oracle: %g\n", worst);
        check("tx-def-samples", worst < TEST_TOL);
    }
    check("tx-span-def",
        n <= fldi_dominoex_tx_begin_span(m) +
        fldi_dominoex_tx_char_span(m) * (int)strlen(msg) +
        fldi_dominoex_tx_end_span(m));
    cfg.mode = FLDI_DOMINOEX_8;
    cfg.fec = 1;
    check("tx-alt-apply", fldi_dominoex_apply_config(m, &cfg) == 0);
    n = tx_text(m, fecmsg, out, cap);
    if (n != dom_tx_alt_txn)
        printf("tx-alt count got %d want %d\n", n, dom_tx_alt_txn);
    check("tx-alt-count", n == dom_tx_alt_txn);
    if (n == dom_tx_alt_txn) {
        float worst = max_abs_diff(out, dom_tx_alt, n);

        printf("tx-alt max diff vs oracle: %g\n", worst);
        check("tx-alt-samples", worst < TEST_TOL);
    }
    check("tx-span-alt",
        n <= fldi_dominoex_tx_begin_span(m) +
        fldi_dominoex_tx_char_span(m) * (int)strlen(fecmsg) +
        fldi_dominoex_tx_end_span(m));
    fldi_dominoex_tx_begin(m, out, cap);
    check("tx-truncated",
        fldi_dominoex_tx_putc(m, 'A', out, 10) == -2);
    check("tx-bad-char", fldi_dominoex_tx_putc(m, 300, out, cap) == -1);
    check("tx-null", fldi_dominoex_tx_putc(NULL, 'A', out, cap) == -1);
    check("tx-idle-null", fldi_dominoex_tx_idle(NULL, out, cap) == -1);
    check("tx-begin-null", fldi_dominoex_tx_begin(NULL, out, cap) == -1);
    check("tx-end-null", fldi_dominoex_tx_end(NULL, out, cap) == -1);
    check("tx-span-null", fldi_dominoex_tx_char_span(NULL) == -1);
    free(out);
    fldi_dominoex_free(m);
}

static void test_tx_multi(void)
{
    const struct {
        fldi_dominoex_mode_t mode;
        const int16_t *vec;
        int txn;
        const char *tag;
    } speeds[] = {
        { FLDI_DOMINOEX_4, dom_tx_ms4, dom_tx_ms4_txn, "ms4" },
        { FLDI_DOMINOEX_5, dom_tx_ms5, dom_tx_ms5_txn, "ms5" },
        { FLDI_DOMINOEX_8, dom_tx_ms8, dom_tx_ms8_txn, "ms8" },
        { FLDI_DOMINOEX_11, dom_tx_ms11, dom_tx_ms11_txn, "ms11" },
        { FLDI_DOMINOEX_16, dom_tx_ms16, dom_tx_ms16_txn, "ms16" },
        { FLDI_DOMINOEX_22, dom_tx_ms22, dom_tx_ms22_txn, "ms22" },
        { FLDI_DOMINOEX_44, dom_tx_ms44, dom_tx_ms44_txn, "ms44" },
        { FLDI_DOMINOEX_88, dom_tx_ms88, dom_tx_ms88_txn, "ms88" },
        { FLDI_DOMINOEX_MICRO, dom_tx_ms0, dom_tx_ms0_txn, "ms0" },
    };
    int i;

    for (i = 0; i < 9; i++) {
        fldi_dominoex_config_t cfg;
        fldi_dominoex_t *m;
        float *out;
        char tag[32];
        int cap = 200000, n;

        fldi_dominoex_default_config(&cfg);
        cfg.mode = speeds[i].mode;
        out = (float *)malloc((size_t)cap * sizeof(*out));
        m = fldi_dominoex_alloc(&cfg);
        if (out == NULL || m == NULL) {
            check("ms-setup", 0);
            free(out);
            fldi_dominoex_free(m);
            return;
        }
        n = tx_text(m, "E", out, cap);
        if (n != speeds[i].txn) {
            printf("tx-%s count got %d want %d\n", speeds[i].tag, n,
                speeds[i].txn);
        }
        snprintf(tag, sizeof(tag), "tx-%s-count", speeds[i].tag);
        check(tag, n == speeds[i].txn);
        if (n == speeds[i].txn) {
            float worst = max_abs_diff(out, speeds[i].vec, n);

            printf("tx-%s max diff vs oracle: %g\n", speeds[i].tag,
                worst);
            snprintf(tag, sizeof(tag), "tx-%s-samples", speeds[i].tag);
            check(tag, worst < TEST_TOL);
        }
        free(out);
        fldi_dominoex_free(m);
    }
}

static void test_rx(void)
{
    static const char *def =
        "\002\rVVV QUICK BROWN FOX 123?\r\004\r";
    static const char *alt =
        "_\r_\rVVV QUICK BROWN FOX 123?              ";
    static const char nul3[3] = { 0, 0, 0 };
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;

    fldi_dominoex_default_config(&cfg);
    m = fldi_dominoex_alloc(&cfg);
    check("rx-setup", m != NULL);
    if (m == NULL)
        return;
    check_rx("rx-def", m, dom_tx_def, 8 * 1024,
        dom_tx_def_txn + 1024, dom_tx_def_n, def, nul3, 3);
    cfg.slowcpu = 1;
    check("rx-slow-apply", fldi_dominoex_apply_config(m, &cfg) == 0);
    check_rx("rx-def-slow", m, dom_tx_def, 8 * 1024,
        dom_tx_def_txn + 1024, dom_tx_def_n, def, nul3, 3);
    cfg.mode = FLDI_DOMINOEX_8;
    cfg.fec = 1;
    cfg.slowcpu = 0;
    check("rx-alt-apply", fldi_dominoex_apply_config(m, &cfg) == 0);
    check_rx("rx-alt", m, dom_tx_alt, 8 * 1024, dom_tx_alt_txn,
        dom_tx_alt_n, alt, nul3, 0);
    check("rx-null",
        fldi_dominoex_rx_feed(NULL, NULL, 0, NULL, 0, NULL, 0,
            NULL) == -1);
    check("rx-max-null", fldi_dominoex_rx_max_chars(NULL, 10) == -1);
    fldi_dominoex_free(m);
}

static void test_rx_multi(void)
{
    static const char nul3[3] = { 0, 0, 0 };
    const struct {
        fldi_dominoex_mode_t mode;
        const int16_t *vec;
        int vecn;
        int txn;
        int symlen;
        const char *expect;
        const char *tag;
    } speeds[] = {
        { FLDI_DOMINOEX_4, dom_tx_ms4, dom_tx_ms4_n,
            dom_tx_ms4_txn, 2048, "\002\rE\r\004\r", "ms4" },
        { FLDI_DOMINOEX_5, dom_tx_ms5, dom_tx_ms5_n,
            dom_tx_ms5_txn, 2048, "\002\rE\r\004\r", "ms5" },
        { FLDI_DOMINOEX_8, dom_tx_ms8, dom_tx_ms8_n,
            dom_tx_ms8_txn, 1024, "\002\rE\r\004\r", "ms8" },
        { FLDI_DOMINOEX_11, dom_tx_ms11, dom_tx_ms11_n,
            dom_tx_ms11_txn, 1024, "\002\rE\r\004\r", "ms11" },
        { FLDI_DOMINOEX_16, dom_tx_ms16, dom_tx_ms16_n,
            dom_tx_ms16_txn, 512, "\002\rE\r\004\r", "ms16" },
        { FLDI_DOMINOEX_22, dom_tx_ms22, dom_tx_ms22_n,
            dom_tx_ms22_txn, 512, "\002\rE\r\004\r", "ms22" },
        { FLDI_DOMINOEX_44, dom_tx_ms44, dom_tx_ms44_n,
            dom_tx_ms44_txn, 256, "\002\rE\r\004\r", "ms44" },
        { FLDI_DOMINOEX_88, dom_tx_ms88, dom_tx_ms88_n,
            dom_tx_ms88_txn, 128, "\002\ro ", "ms88" },
        { FLDI_DOMINOEX_MICRO, dom_tx_ms0, dom_tx_ms0_n,
            dom_tx_ms0_txn, 4000, "E\r", "ms0" },
    };
    int i;

    for (i = 0; i < 9; i++) {
        fldi_dominoex_config_t cfg;
        fldi_dominoex_t *m;
        char tag[32];

        fldi_dominoex_default_config(&cfg);
        cfg.mode = speeds[i].mode;
        m = fldi_dominoex_alloc(&cfg);
        if (m == NULL) {
            check("msrx-setup", 0);
            return;
        }
        snprintf(tag, sizeof(tag), "rx-%s", speeds[i].tag);
        check_rx(tag, m, speeds[i].vec, 8 * speeds[i].symlen,
            speeds[i].txn + speeds[i].symlen, speeds[i].vecn,
            speeds[i].expect, nul3, 3);
        fldi_dominoex_free(m);
    }
}

static void test_spans(void)
{
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;
    float *out;
    int cap = 100000;
    int c, ok = 1;

    fldi_dominoex_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_dominoex_alloc(&cfg);
    if (out == NULL || m == NULL) {
        check("span-setup", 0);
        free(out);
        fldi_dominoex_free(m);
        return;
    }
    if (fldi_dominoex_tx_begin(m, out, cap) >
        fldi_dominoex_tx_begin_span(m))
        ok = 0;
    for (c = 0; c < 256; c++) {
        if (fldi_dominoex_tx_putc(m, c, out, cap) >
            fldi_dominoex_tx_char_span(m))
            ok = 0;
        if (fldi_dominoex_tx_idle(m, out, cap) >
            fldi_dominoex_tx_idle_span(m))
            ok = 0;
    }
    if (fldi_dominoex_tx_end(m, out, cap) >
        fldi_dominoex_tx_end_span(m))
        ok = 0;
    check("span-plain", ok);
    cfg.fec = 1;
    ok = 1;
    if (fldi_dominoex_apply_config(m, &cfg) != 0)
        ok = 0;
    if (fldi_dominoex_tx_begin(m, out, cap) >
        fldi_dominoex_tx_begin_span(m))
        ok = 0;
    for (c = 0; c < 256; c++) {
        if (fldi_dominoex_tx_putc(m, c, out, cap) >
            fldi_dominoex_tx_char_span(m))
            ok = 0;
        if (fldi_dominoex_tx_idle(m, out, cap) >
            fldi_dominoex_tx_idle_span(m))
            ok = 0;
    }
    if (fldi_dominoex_tx_end(m, out, cap) >
        fldi_dominoex_tx_end_span(m))
        ok = 0;
    check("span-fec", ok);
    fldi_dominoex_tx_begin(m, out, cap);
    check("span-fec-lf", fldi_dominoex_tx_putc(m, '\n', out, cap) == 0);
    free(out);
    fldi_dominoex_free(m);
}

static void test_secondary(void)
{
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;
    float *out;
    int cap = 100000;

    fldi_dominoex_default_config(&cfg);
    cfg.secondary_text = "AB";
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_dominoex_alloc(&cfg);
    if (out == NULL || m == NULL) {
        check("sec-setup", 0);
        free(out);
        fldi_dominoex_free(m);
        return;
    }
    /* Rotation persists across transmissions, as upstream keeps
     * the secondary pointer in function-static storage. */
    {
        float *idle1 = out;
        float *idle2 = out + 10000;
        float *idle3 = out + 20000;
        int n1, n2, n3;

        fldi_dominoex_tx_begin(m, out + 30000, cap - 30000);
        n1 = fldi_dominoex_tx_idle(m, idle1, 10000);
        n2 = fldi_dominoex_tx_idle(m, idle2, 10000);
        fldi_dominoex_tx_begin(m, out + 30000, cap - 30000);
        n3 = fldi_dominoex_tx_idle(m, idle3, 10000);
        check("sec-len", n1 == 3 * 1024 && n2 == 3 * 1024 &&
            n3 == 3 * 1024);
        check("sec-cycle", n1 == n3 &&
            memcmp(idle1, idle3, (size_t)n1 * sizeof(*idle1)) == 0);
        check("sec-diff", n1 == n2 &&
            memcmp(idle1, idle2, (size_t)n1 * sizeof(*idle1)) != 0);
    }
    free(out);
    fldi_dominoex_free(m);
}

static int loop_pattern(fldi_dominoex_t *m, float *out, int cap)
{
    static const char *a = "VVV DE ";
    static const char *b = "TEST 789?";
    int i, n, total = 0;

    n = fldi_dominoex_tx_begin(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    for (i = 0; a[i] != '\0'; i++) {
        n = fldi_dominoex_tx_putc(m, (unsigned char)a[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; i < 2; i++) {
        n = fldi_dominoex_tx_idle(m, out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; b[i] != '\0'; i++) {
        n = fldi_dominoex_tx_putc(m, (unsigned char)b[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; i < 2; i++) {
        n = fldi_dominoex_tx_idle(m, out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_dominoex_tx_end(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    return total;
}

/* Acquisition emits a short toolchain-dependent transient before
 * the first stable character: trigger near-ties in the Viterbi
 * bitstream shift with float rounding. The stable run after it
 * is exact on every toolchain, so the window is anchored at the
 * back: the collected output must end with the expected stable
 * string, preceded by at most a few transient bytes. */
#define LOOP_TRANSIENT_MAX 4

static int loop_anchor(const char *got, int n, const char *expect,
    int en)
{
    int off = n - en;

    if (off < 0 || off > LOOP_TRANSIENT_MAX)
        return -1;
    if (memcmp(got + off, expect, (size_t)en) != 0)
        return -1;
    return off;
}

/* Round-trip through the port transmitter and receiver with
 * mid-stream secondary text. Pinned against the upstream
 * oracle decoding this same port-generated audio. */
static void loop_check(const char *tag, fldi_dominoex_config_t *cfg,
    int symlen, const char *expect_pri, const char *expect_sec,
    int expect_sec_n)
{
    fldi_dominoex_t *tx, *rx;
    float *audio, *chunk;
    int cap = 600000, txn, total, warm, tail, pos;
    char pri[1024], sec[1024];
    int npri = 0, nsec = 0;

    tx = fldi_dominoex_alloc(cfg);
    rx = fldi_dominoex_alloc(cfg);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    chunk = (float *)malloc(511 * sizeof(*chunk));
    if (tx == NULL || rx == NULL || audio == NULL || chunk == NULL) {
        check(tag, 0);
        fldi_dominoex_free(tx);
        fldi_dominoex_free(rx);
        free(audio);
        free(chunk);
        return;
    }
    txn = loop_pattern(tx, audio, cap - 2 * symlen);
    if (txn < 0) {
        check(tag, 0);
        fldi_dominoex_free(tx);
        fldi_dominoex_free(rx);
        free(audio);
        free(chunk);
        return;
    }
    memset(audio + txn, 0, (size_t)(2 * symlen) * sizeof(*audio));
    total = txn + 2 * symlen;
    warm = 8 * symlen;
    tail = txn + (cfg->fec ? 0 : symlen);
    pos = 0;
    memset(pri, 0, sizeof(pri));
    memset(sec, 0, sizeof(sec));
    while (pos < total) {
        int len = total - pos > 511 ? 511 : total - pos;
        int i, got, sgot;

        for (i = 0; i < len; i++)
            chunk[i] = audio[pos + i];
        if (pos + len <= warm || pos >= tail) {
            char dp[64], ds[64];

            got = fldi_dominoex_rx_feed(rx, chunk, len, dp,
                (int)sizeof(dp), ds, (int)sizeof(ds), &sgot);
        } else {
            got = fldi_dominoex_rx_feed(rx, chunk, len, pri + npri,
                (int)sizeof(pri) - npri, sec + nsec,
                (int)sizeof(sec) - nsec, &sgot);
            if (got >= 0) {
                npri += got;
                nsec += sgot;
            }
        }
        if (got < 0)
            break;
        pos += len;
    }
    if (pos == total &&
        loop_anchor(pri, npri, expect_pri,
            (int)strlen(expect_pri)) >= 0 &&
        loop_anchor(sec, nsec, expect_sec, expect_sec_n) >= 0) {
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
    fldi_dominoex_free(tx);
    fldi_dominoex_free(rx);
    free(audio);
    free(chunk);
}

static void test_loopback(void)
{
    static const char sec11[7] = { 'A', 'b', '1', '?', 0, 0, 0 };
    fldi_dominoex_config_t cfg;

    fldi_dominoex_default_config(&cfg);
    cfg.secondary_text = "Ab1?";
    loop_check("loop-plain", &cfg, 1024, "\002\rVVV DE TEST 789?\r\004\r",
        sec11, 7);
    cfg.mode = FLDI_DOMINOEX_8;
    cfg.fec = 1;
    loop_check("loop-fec", &cfg, 1024, "_\r_\rVVV DE TEST 789?", "AB1",
        3);
    fldi_dominoex_default_config(&cfg);
    cfg.secondary_text = "Ab1?";
    cfg.reverse = 1;
    loop_check("loop-rev", &cfg, 1024, "\002\rVVV DE TEST 789?\r\004\r",
        sec11, 7);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_def.wav",
            dom_tx_def_rate, &dom_tx_def, &dom_tx_def_n) != 0) {
        printf("cannot load dom_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_alt.wav",
            dom_tx_alt_rate, &dom_tx_alt, &dom_tx_alt_n) != 0) {
        printf("cannot load dom_tx_alt.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms4.wav",
            dom_tx_ms4_rate, &dom_tx_ms4, &dom_tx_ms4_n) != 0) {
        printf("cannot load dom_tx_ms4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms5.wav",
            dom_tx_ms5_rate, &dom_tx_ms5, &dom_tx_ms5_n) != 0) {
        printf("cannot load dom_tx_ms5.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms8.wav",
            dom_tx_ms8_rate, &dom_tx_ms8, &dom_tx_ms8_n) != 0) {
        printf("cannot load dom_tx_ms8.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms11.wav",
            dom_tx_ms11_rate, &dom_tx_ms11, &dom_tx_ms11_n) != 0) {
        printf("cannot load dom_tx_ms11.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms16.wav",
            dom_tx_ms16_rate, &dom_tx_ms16, &dom_tx_ms16_n) != 0) {
        printf("cannot load dom_tx_ms16.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms22.wav",
            dom_tx_ms22_rate, &dom_tx_ms22, &dom_tx_ms22_n) != 0) {
        printf("cannot load dom_tx_ms22.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms44.wav",
            dom_tx_ms44_rate, &dom_tx_ms44, &dom_tx_ms44_n) != 0) {
        printf("cannot load dom_tx_ms44.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms88.wav",
            dom_tx_ms88_rate, &dom_tx_ms88, &dom_tx_ms88_n) != 0) {
        printf("cannot load dom_tx_ms88.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "dom_tx_ms0.wav",
            dom_tx_ms0_rate, &dom_tx_ms0, &dom_tx_ms0_n) != 0) {
        printf("cannot load dom_tx_ms0.wav: %s\n",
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
    if (fails == 0)
        printf("dominoex: all passed\n");
    return fails != 0;
}
