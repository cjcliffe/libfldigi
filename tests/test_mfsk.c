#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/mfsk.h>

#include "vectors/mfsk_meta.inc"
#include "wav.h"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *mfsk_tx_def;
static int mfsk_tx_def_n;
static int16_t *mfsk_tx_alt;
static int mfsk_tx_alt_n;
static int16_t *mfsk_tx_ms4;
static int mfsk_tx_ms4_n;
static int16_t *mfsk_tx_ms8;
static int mfsk_tx_ms8_n;
static int16_t *mfsk_tx_ms11;
static int mfsk_tx_ms11_n;
static int16_t *mfsk_tx_ms16;
static int mfsk_tx_ms16_n;
static int16_t *mfsk_tx_ms22;
static int mfsk_tx_ms22_n;
static int16_t *mfsk_tx_ms31;
static int mfsk_tx_ms31_n;
static int16_t *mfsk_tx_ms32;
static int mfsk_tx_ms32_n;
static int16_t *mfsk_tx_ms64;
static int mfsk_tx_ms64_n;
static int16_t *mfsk_tx_ms128;
static int mfsk_tx_ms128_n;
static int16_t *mfsk_tx_ms640;
static int mfsk_tx_ms640_n;
static int16_t *mfsk_tx_ms1280;
static int mfsk_tx_ms1280_n;
static int16_t *mfsk_tx_rev;
static int mfsk_tx_rev_n;
static int16_t *mfsk_tx_pic;
static int mfsk_tx_pic_n;
static int16_t *mfsk_tx_pic2;
static int mfsk_tx_pic2_n;

#define TEST_TOL 1e-4f

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static int tx_text(fldi_mfsk_t *m, const char *text, float *out,
    int cap)
{
    int i, n, total = 0;

    n = fldi_mfsk_tx_begin(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    for (i = 0; text[i] != '\0'; i++) {
        n = fldi_mfsk_tx_putc(m, (unsigned char)text[i],
            out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_mfsk_tx_end(m, out + total, cap - total);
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

static int rx_audio(fldi_mfsk_t *m, const int16_t *vec, int n,
    char *text, int cap)
{
    int pos = 0, total = 0, got;
    float *chunk = (float *)malloc(511 * sizeof(*chunk));

    if (chunk == NULL)
        return -1;
    while (pos < n) {
        int len = n - pos > 511 ? 511 : n - pos;
        int i;

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        got = fldi_mfsk_rx_feed(m, chunk, len, text + total,
            cap - total);
        if (got < 0) {
            free(chunk);
            return -1;
        }
        total += got;
        pos += len;
    }
    free(chunk);
    return total;
}

static void check_rx(const char *tag, fldi_mfsk_t *m,
    const int16_t *vec, int n, const char *expect)
{
    char text[1024];
    int nchars;

    memset(text, 0, sizeof(text));
    nchars = rx_audio(m, vec, n, text, (int)sizeof(text) - 1);
    if (nchars < 0) {
        check(tag, 0);
        return;
    }
    if (nchars == (int)strlen(expect) &&
        memcmp(text, expect, (size_t)nchars) == 0) {
        check(tag, 1);
        return;
    }
    check(tag, 0);
    {
        int i;

        printf("%s got %d chars: [", tag, nchars);
        for (i = 0; i < nchars; i++)
            printf("%02x ", (unsigned char)text[i]);
        printf("]\n");
    }
}

static void test_config(void)
{
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;

    fldi_mfsk_default_config(&cfg);
    check("cfg-default",
        cfg.mode == FLDI_MFSK16 && cfg.center_hz == 1500.0 &&
        cfg.reverse == 0 && cfg.afc == 1 &&
        cfg.squelch_open == 1 && cfg.squelch_value == 5.0 &&
        cfg.txlevel_db == -3.0);
    check("rate-4", fldi_mfsk_native_rate(FLDI_MFSK4) == 8000);
    check("rate-8", fldi_mfsk_native_rate(FLDI_MFSK8) == 8000);
    check("rate-11", fldi_mfsk_native_rate(FLDI_MFSK11) == 11025);
    check("rate-16", fldi_mfsk_native_rate(FLDI_MFSK16) == 8000);
    check("rate-22", fldi_mfsk_native_rate(FLDI_MFSK22) == 11025);
    check("rate-31", fldi_mfsk_native_rate(FLDI_MFSK31) == 8000);
    check("rate-32", fldi_mfsk_native_rate(FLDI_MFSK32) == 8000);
    check("rate-64", fldi_mfsk_native_rate(FLDI_MFSK64) == 8000);
    check("rate-128", fldi_mfsk_native_rate(FLDI_MFSK128) == 8000);
    check("rate-64l", fldi_mfsk_native_rate(FLDI_MFSK64L) == 8000);
    check("rate-128l", fldi_mfsk_native_rate(FLDI_MFSK128L) == 8000);
    check("rate-bad",
        fldi_mfsk_native_rate((fldi_mfsk_mode_t)99) == -1);
    m = fldi_mfsk_alloc(NULL);
    check("cfg-alloc", m != NULL);
    if (m == NULL)
        return;
    cfg.mode = (fldi_mfsk_mode_t)99;
    check("cfg-bad-mode", fldi_mfsk_apply_config(m, &cfg) != 0);
    fldi_mfsk_default_config(&cfg);
    cfg.center_hz = 0.0;
    check("cfg-bad-center", fldi_mfsk_apply_config(m, &cfg) != 0);
    fldi_mfsk_default_config(&cfg);
    cfg.txlevel_db = HUGE_VAL;
    check("cfg-bad-level", fldi_mfsk_apply_config(m, &cfg) != 0);
    fldi_mfsk_default_config(&cfg);
    check("cfg-apply-null", fldi_mfsk_apply_config(NULL, &cfg) != 0);
    check("cfg-apply-nullcfg",
        fldi_mfsk_apply_config(m, NULL) != 0);
    check("cfg-still-def",
        fldi_mfsk_tx_putc_span(m) == 6 * 512 &&
        fldi_mfsk_tx_begin_span(m) == 36 * 512 &&
        fldi_mfsk_tx_idle_span(m) == 22 * 512 &&
        fldi_mfsk_tx_end_span(m) == 72 * 512);
    fldi_mfsk_free(m);
    fldi_mfsk_free(NULL);
}

static void test_tx(void)
{
    static const char *msg = "VVV QUICK BROWN FOX 123?";
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;
    float *out;
    int cap = 300000, n;

    fldi_mfsk_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_mfsk_alloc(&cfg);
    check("tx-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL) {
        free(out);
        fldi_mfsk_free(m);
        return;
    }
    n = tx_text(m, msg, out, cap);
    if (n != mfsk_tx_def_txn)
        printf("tx-def count got %d want %d\n", n, mfsk_tx_def_txn);
    check("tx-def-count", n == mfsk_tx_def_txn);
    if (n == mfsk_tx_def_txn) {
        float worst = max_abs_diff(out, mfsk_tx_def, n);

        printf("tx-def max diff vs oracle: %g\n", worst);
        check("tx-def-samples", worst < TEST_TOL);
    }
    check("tx-span-def",
        n <= fldi_mfsk_tx_begin_span(m) +
        fldi_mfsk_tx_putc_span(m) * (int)strlen(msg) +
        fldi_mfsk_tx_end_span(m));
    cfg.mode = FLDI_MFSK8;
    check("tx-alt-apply", fldi_mfsk_apply_config(m, &cfg) == 0);
    n = tx_text(m, msg, out, cap);
    if (n != mfsk_tx_alt_txn)
        printf("tx-alt count got %d want %d\n", n, mfsk_tx_alt_txn);
    check("tx-alt-count", n == mfsk_tx_alt_txn);
    if (n == mfsk_tx_alt_txn) {
        float worst = max_abs_diff(out, mfsk_tx_alt, n);

        printf("tx-alt max diff vs oracle: %g\n", worst);
        check("tx-alt-samples", worst < TEST_TOL);
    }
    free(out);
    fldi_mfsk_free(m);
}

static void test_tx_multi(void)
{
    static const fldi_mfsk_mode_t modes[] = {
        FLDI_MFSK4, FLDI_MFSK8, FLDI_MFSK11, FLDI_MFSK16,
        FLDI_MFSK22, FLDI_MFSK31, FLDI_MFSK32, FLDI_MFSK64,
        FLDI_MFSK128, FLDI_MFSK64L, FLDI_MFSK128L
    };
    const int16_t *vecs[] = {
        mfsk_tx_ms4, mfsk_tx_ms8, mfsk_tx_ms11, mfsk_tx_ms16,
        mfsk_tx_ms22, mfsk_tx_ms31, mfsk_tx_ms32, mfsk_tx_ms64,
        mfsk_tx_ms128, mfsk_tx_ms640, mfsk_tx_ms1280
    };
    const int txns[] = {
        mfsk_tx_ms4_txn, mfsk_tx_ms8_txn, mfsk_tx_ms11_txn,
        mfsk_tx_ms16_txn, mfsk_tx_ms22_txn, mfsk_tx_ms31_txn,
        mfsk_tx_ms32_txn, mfsk_tx_ms64_txn, mfsk_tx_ms128_txn,
        mfsk_tx_ms640_txn, mfsk_tx_ms1280_txn
    };
    static const char *tags[] = {
        "4", "8", "11", "16", "22", "31", "32", "64", "128",
        "64l", "128l"
    };
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;
    float *out;
    int cap = 300000, i;

    fldi_mfsk_default_config(&cfg);
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_mfsk_alloc(&cfg);
    check("txm-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL) {
        free(out);
        fldi_mfsk_free(m);
        return;
    }
    for (i = 0; i < 11; i++) {
        char tag[32];
        int n;

        cfg.mode = modes[i];
        snprintf(tag, sizeof(tag), "txm-%s-apply", tags[i]);
        check(tag, fldi_mfsk_apply_config(m, &cfg) == 0);
        n = tx_text(m, "E", out, cap);
        snprintf(tag, sizeof(tag), "txm-%s-count", tags[i]);
        if (n != txns[i])
            printf("%s got %d want %d\n", tag, n, txns[i]);
        check(tag, n == txns[i]);
        if (n == txns[i]) {
            float worst = max_abs_diff(out, vecs[i], n);

            snprintf(tag, sizeof(tag), "txm-%s-samples", tags[i]);
            if (worst >= TEST_TOL)
                printf("%s worst %g\n", tag, worst);
            check(tag, worst < TEST_TOL);
        }
        snprintf(tag, sizeof(tag), "txm-%s-span", tags[i]);
        check(tag, n <= fldi_mfsk_tx_begin_span(m) +
            fldi_mfsk_tx_putc_span(m) + fldi_mfsk_tx_end_span(m));
    }
    free(out);
    fldi_mfsk_free(m);
}

static void test_rx(void)
{
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;

    fldi_mfsk_default_config(&cfg);
    m = fldi_mfsk_alloc(&cfg);
    check("rx-setup", m != NULL);
    if (m == NULL)
        return;
    check_rx("rx-def", m, mfsk_tx_def, mfsk_tx_def_n,
        "\r\002\rVVV QUICK BROWN FOX 123?\r\004\r");
    cfg.mode = FLDI_MFSK8;
    check("rx-alt-apply", fldi_mfsk_apply_config(m, &cfg) == 0);
    check_rx("rx-alt", m, mfsk_tx_alt, mfsk_tx_alt_n,
        "r\r\002\rVVV QUICK BROWN FOX 123?\r\004\r");
    fldi_mfsk_free(m);
}

static void test_rx_multi(void)
{
    static const fldi_mfsk_mode_t modes[] = {
        FLDI_MFSK4, FLDI_MFSK8, FLDI_MFSK11, FLDI_MFSK16,
        FLDI_MFSK22, FLDI_MFSK31, FLDI_MFSK32, FLDI_MFSK64,
        FLDI_MFSK128, FLDI_MFSK64L, FLDI_MFSK128L
    };
    const int16_t *vecs[] = {
        mfsk_tx_ms4, mfsk_tx_ms8, mfsk_tx_ms11, mfsk_tx_ms16,
        mfsk_tx_ms22, mfsk_tx_ms31, mfsk_tx_ms32, mfsk_tx_ms64,
        mfsk_tx_ms128, mfsk_tx_ms640, mfsk_tx_ms1280
    };
    const int lens[] = {
        mfsk_tx_ms4_n, mfsk_tx_ms8_n, mfsk_tx_ms11_n,
        mfsk_tx_ms16_n, mfsk_tx_ms22_n, mfsk_tx_ms31_n,
        mfsk_tx_ms32_n, mfsk_tx_ms64_n, mfsk_tx_ms128_n,
        mfsk_tx_ms640_n, mfsk_tx_ms1280_n
    };
    static const char *tags[] = {
        "4", "8", "11", "16", "22", "31", "32", "64", "128",
        "64l", "128l"
    };
    static const char *expects[] = {
        "r\r\002\rE\r\004\r",
        "r\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "eF\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "\r\002\rE\r\004\r",
        "q\036 t n eu\r\002\rE\r\004\r"
    };
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;
    int i;

    fldi_mfsk_default_config(&cfg);
    m = fldi_mfsk_alloc(&cfg);
    check("rxm-setup", m != NULL);
    if (m == NULL)
        return;
    for (i = 0; i < 11; i++) {
        char tag[32];

        cfg.mode = modes[i];
        snprintf(tag, sizeof(tag), "rxm-%s-apply", tags[i]);
        check(tag, fldi_mfsk_apply_config(m, &cfg) == 0);
        snprintf(tag, sizeof(tag), "rxm-%s", tags[i]);
        check_rx(tag, m, vecs[i], lens[i], expects[i]);
    }
    fldi_mfsk_free(m);
}

static void test_modes(void)
{
    static const char *msg = "VVV QUICK BROWN FOX 123?";
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;
    float *out;
    int cap = 300000, n;

    fldi_mfsk_default_config(&cfg);
    cfg.reverse = 1;
    out = (float *)malloc((size_t)cap * sizeof(*out));
    m = fldi_mfsk_alloc(&cfg);
    check("mode-setup", out != NULL && m != NULL);
    if (out == NULL || m == NULL) {
        free(out);
        fldi_mfsk_free(m);
        return;
    }
    n = tx_text(m, msg, out, cap);
    check("mode-rev-tx-count", n == mfsk_tx_rev_txn);
    if (n == mfsk_tx_rev_txn) {
        float worst = max_abs_diff(out, mfsk_tx_rev, n);

        if (worst >= TEST_TOL)
            printf("mode-rev-tx worst %g\n", worst);
        check("mode-rev-tx-samples", worst < TEST_TOL);
    }
    check_rx("mode-rev-rx", m, mfsk_tx_rev, mfsk_tx_rev_n,
        "\r\002\rVVV QUICK BROWN FOX 123?\r\004\r");
    cfg.reverse = 0;
    cfg.afc = 0;
    check("mode-noafc-apply",
        fldi_mfsk_apply_config(m, &cfg) == 0);
    check_rx("mode-noafc-rx", m, mfsk_tx_def, mfsk_tx_def_n,
        "\r\002\rVVV QUICK BROWN FOX 123?\r\004\r");
    cfg.afc = 1;
    cfg.squelch_value = 1e9;
    check("mode-nosquelch-apply",
        fldi_mfsk_apply_config(m, &cfg) == 0);
    check_rx("mode-nosquelch-rx", m, mfsk_tx_def, mfsk_tx_def_n,
        "\r\002\rVVV QUICK BROWN FOX 123?\r\004\r");
    cfg.squelch_value = 5.0;
    cfg.squelch_open = 0;
    check("mode-closed-apply",
        fldi_mfsk_apply_config(m, &cfg) == 0);
    check_rx("mode-closed-rx", m, mfsk_tx_def, mfsk_tx_def_n, "");
    free(out);
    fldi_mfsk_free(m);
}

static void test_picture(void)
{
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;

    fldi_mfsk_default_config(&cfg);
    m = fldi_mfsk_alloc(&cfg);
    check("pic-setup", m != NULL);
    if (m == NULL)
        return;
    check_rx("pic-skip", m, mfsk_tx_pic, mfsk_tx_pic_n,
        "\r\002\rHELLO Pic:80x60;");
    check("pic-recover", fldi_mfsk_apply_config(m, &cfg) == 0);
    check_rx("pic-reacquire", m, mfsk_tx_pic2, mfsk_tx_pic2_n,
        "\r\002\rHELLO Pic:8x6; WORLv\r\004\r");
    fldi_mfsk_free(m);
}

static int loop_pattern(fldi_mfsk_t *m, float *out, int cap)
{
    static const char *a = "VVV DE ";
    static const char *b = "TEST 789?";
    int i, n, total = 0;

    n = fldi_mfsk_tx_begin(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    for (i = 0; a[i] != '\0'; i++) {
        n = fldi_mfsk_tx_putc(m, (unsigned char)a[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; i < 2; i++) {
        n = fldi_mfsk_tx_idle(m, out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; b[i] != '\0'; i++) {
        n = fldi_mfsk_tx_putc(m, (unsigned char)b[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    for (i = 0; i < 2; i++) {
        n = fldi_mfsk_tx_idle(m, out + total, cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_mfsk_tx_end(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    return total;
}

/* Round-trip through the port transmitter and receiver. Pinned
 * against the upstream oracle decoding this same
 * port-generated audio. */
static void loop_check(const char *tag, fldi_mfsk_config_t *cfg,
    int symlen, const char *expect)
{
    fldi_mfsk_t *tx, *rx;
    float *audio, *chunk;
    int cap = 600000, txn, total, warm, tail, pos;
    char text[1024];
    int nchars = 0;

    tx = fldi_mfsk_alloc(cfg);
    rx = fldi_mfsk_alloc(cfg);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    chunk = (float *)malloc(511 * sizeof(*chunk));
    if (tx == NULL || rx == NULL || audio == NULL || chunk == NULL) {
        check(tag, 0);
        fldi_mfsk_free(tx);
        fldi_mfsk_free(rx);
        free(audio);
        free(chunk);
        return;
    }
    txn = loop_pattern(tx, audio, cap - 4096);
    if (txn < 0) {
        check(tag, 0);
        fldi_mfsk_free(tx);
        fldi_mfsk_free(rx);
        free(audio);
        free(chunk);
        return;
    }
    memset(audio + txn, 0, 4096 * sizeof(*audio));
    total = txn + 4096;
    warm = 8 * symlen;
    tail = txn + symlen;
    pos = 0;
    memset(text, 0, sizeof(text));
    while (pos < total) {
        int len = total - pos > 511 ? 511 : total - pos;
        int i, got;

        for (i = 0; i < len; i++)
            chunk[i] = audio[pos + i];
        if (pos + len <= warm || pos >= tail) {
            char drop[64];

            got = fldi_mfsk_rx_feed(rx, chunk, len, drop,
                (int)sizeof(drop));
        } else {
            got = fldi_mfsk_rx_feed(rx, chunk, len, text + nchars,
                (int)sizeof(text) - nchars);
            if (got >= 0)
                nchars += got;
        }
        if (got < 0)
            break;
        pos += len;
    }
    if (pos == total && nchars == (int)strlen(expect) &&
        memcmp(text, expect, (size_t)nchars) == 0) {
        check(tag, 1);
    } else {
        int i;

        check(tag, 0);
        printf("%s got %d chars: [", tag, nchars);
        for (i = 0; i < nchars; i++)
            printf("%02x ", (unsigned char)text[i]);
        printf("]\n");
    }
    fldi_mfsk_free(tx);
    fldi_mfsk_free(rx);
    free(audio);
    free(chunk);
}

static void test_loopback(void)
{
    fldi_mfsk_config_t cfg;

    fldi_mfsk_default_config(&cfg);
    loop_check("loop-16", &cfg, 512,
        "\r\002\rVVV DE TEST 789?\r\004\r");
    cfg.mode = FLDI_MFSK8;
    loop_check("loop-8", &cfg, 1024,
        "r\r\002\rVVV DE TEST 789?\r\004\r");
    fldi_mfsk_default_config(&cfg);
    cfg.reverse = 1;
    loop_check("loop-rev", &cfg, 512,
        "\r\002\rVVV DE TEST 789?\r\004\r");
    fldi_mfsk_default_config(&cfg);
    cfg.center_hz = 1200.0;
    loop_check("loop-c12", &cfg, 512,
        "\r\002\rVVV DE TEST 789?\r\004\r");
}

static void test_spans(void)
{
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;

    fldi_mfsk_default_config(&cfg);
    m = fldi_mfsk_alloc(&cfg);
    check("span-setup", m != NULL);
    if (m == NULL)
        return;
    check("span-rx", fldi_mfsk_rx_max_chars(m, 8000) > 30);
    check("span-rx-null", fldi_mfsk_rx_max_chars(NULL, 8000) == -1);
    check("span-begin-null", fldi_mfsk_tx_begin_span(NULL) == -1);
    check("span-putc-null", fldi_mfsk_tx_putc_span(NULL) == -1);
    check("span-idle-null", fldi_mfsk_tx_idle_span(NULL) == -1);
    check("span-end-null", fldi_mfsk_tx_end_span(NULL) == -1);
    fldi_mfsk_free(m);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_def.wav",
            mfsk_tx_def_rate, &mfsk_tx_def, &mfsk_tx_def_n) != 0) {
        printf("cannot load mfsk_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_alt.wav",
            mfsk_tx_alt_rate, &mfsk_tx_alt, &mfsk_tx_alt_n) != 0) {
        printf("cannot load mfsk_tx_alt.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms4.wav",
            mfsk_tx_ms4_rate, &mfsk_tx_ms4, &mfsk_tx_ms4_n) != 0) {
        printf("cannot load mfsk_tx_ms4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms8.wav",
            mfsk_tx_ms8_rate, &mfsk_tx_ms8, &mfsk_tx_ms8_n) != 0) {
        printf("cannot load mfsk_tx_ms8.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms11.wav",
            mfsk_tx_ms11_rate, &mfsk_tx_ms11, &mfsk_tx_ms11_n) != 0) {
        printf("cannot load mfsk_tx_ms11.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms16.wav",
            mfsk_tx_ms16_rate, &mfsk_tx_ms16, &mfsk_tx_ms16_n) != 0) {
        printf("cannot load mfsk_tx_ms16.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms22.wav",
            mfsk_tx_ms22_rate, &mfsk_tx_ms22, &mfsk_tx_ms22_n) != 0) {
        printf("cannot load mfsk_tx_ms22.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms31.wav",
            mfsk_tx_ms31_rate, &mfsk_tx_ms31, &mfsk_tx_ms31_n) != 0) {
        printf("cannot load mfsk_tx_ms31.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms32.wav",
            mfsk_tx_ms32_rate, &mfsk_tx_ms32, &mfsk_tx_ms32_n) != 0) {
        printf("cannot load mfsk_tx_ms32.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms64.wav",
            mfsk_tx_ms64_rate, &mfsk_tx_ms64, &mfsk_tx_ms64_n) != 0) {
        printf("cannot load mfsk_tx_ms64.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms128.wav",
            mfsk_tx_ms128_rate, &mfsk_tx_ms128, &mfsk_tx_ms128_n) != 0) {
        printf("cannot load mfsk_tx_ms128.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms640.wav",
            mfsk_tx_ms640_rate, &mfsk_tx_ms640, &mfsk_tx_ms640_n) != 0) {
        printf("cannot load mfsk_tx_ms640.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_ms1280.wav",
            mfsk_tx_ms1280_rate, &mfsk_tx_ms1280, &mfsk_tx_ms1280_n) != 0) {
        printf("cannot load mfsk_tx_ms1280.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_rev.wav",
            mfsk_tx_rev_rate, &mfsk_tx_rev, &mfsk_tx_rev_n) != 0) {
        printf("cannot load mfsk_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_pic.wav",
            mfsk_tx_pic_rate, &mfsk_tx_pic, &mfsk_tx_pic_n) != 0) {
        printf("cannot load mfsk_tx_pic.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "mfsk_tx_pic2.wav",
            mfsk_tx_pic2_rate, &mfsk_tx_pic2, &mfsk_tx_pic2_n) != 0) {
        printf("cannot load mfsk_tx_pic2.wav: %s\n",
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
    test_modes();
    test_picture();
    test_loopback();
    test_spans();
    if (fails == 0)
        printf("mfsk: all passed\n");
    return fails != 0;
}
