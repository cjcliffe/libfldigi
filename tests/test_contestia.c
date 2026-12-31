#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/contestia.h>

#include "vectors/contestia_meta.inc"
#include "wav.h"
#include "vectors/conty_rx.inc"

/* Transmit vectors, loaded at runtime from tests/vectors. */
static int16_t *cty_tx_def;
static int cty_tx_def_n;
static int16_t *cty_tx_alt;
static int cty_tx_alt_n;
static int16_t *cty_tx_rev;
static int cty_tx_rev_n;
static int16_t *cty_tx_x8bit;
static int cty_tx_x8bit_n;
static int16_t *cty_tx_notones;
static int cty_tx_notones_n;
static int16_t *cty_tx_sync;
static int cty_tx_sync_n;
static int16_t *cty_tx_ms1_0;
static int cty_tx_ms1_0_n;
static int16_t *cty_tx_ms1_1;
static int cty_tx_ms1_1_n;
static int16_t *cty_tx_ms1_2;
static int cty_tx_ms1_2_n;
static int16_t *cty_tx_ms1_3;
static int cty_tx_ms1_3_n;
static int16_t *cty_tx_ms1_4;
static int cty_tx_ms1_4_n;
static int16_t *cty_tx_ms2_0;
static int cty_tx_ms2_0_n;
static int16_t *cty_tx_ms2_1;
static int cty_tx_ms2_1_n;
static int16_t *cty_tx_ms2_2;
static int cty_tx_ms2_2_n;
static int16_t *cty_tx_ms2_3;
static int cty_tx_ms2_3_n;
static int16_t *cty_tx_ms2_4;
static int cty_tx_ms2_4_n;
static int16_t *cty_tx_ms3_1;
static int cty_tx_ms3_1_n;
static int16_t *cty_tx_ms3_2;
static int cty_tx_ms3_2_n;
static int16_t *cty_tx_ms3_3;
static int cty_tx_ms3_3_n;
static int16_t *cty_tx_ms3_4;
static int cty_tx_ms3_4_n;
static int16_t *cty_tx_ms4_3;
static int cty_tx_ms4_3_n;
static int16_t *cty_tx_ms4_4;
static int cty_tx_ms4_4_n;
static int16_t *cty_tx_ms5_2;
static int cty_tx_ms5_2_n;
static int16_t *cty_tx_ms5_3;
static int cty_tx_ms5_3_n;
static int16_t *cty_tx_ms5_4;
static int cty_tx_ms5_4_n;

#define TEST_TOL 1e-4f

static int fails = 0;

static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    }
}

static int tx_text(fldi_contestia_t *m, const unsigned char *text,
    int len, float *out, int cap)
{
    int i, n, total = 0;

    n = fldi_contestia_tx_begin(m, out + total, cap - total);
    if (n < 0)
        return -1;
    total += n;
    for (i = 0; i < len; i++) {
        n = fldi_contestia_tx_putc(m, text[i], out + total,
            cap - total);
        if (n < 0)
            return -1;
        total += n;
    }
    n = fldi_contestia_tx_end(m, out + total, cap - total);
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

static int rx_audio(fldi_contestia_t *m, const int16_t *vec, int n,
    char *text, int cap, int *span_ok)
{
    int pos = 0, total = 0, got;

    *span_ok = 1;
    while (pos < n) {
        int len = n - pos > 512 ? 512 : n - pos;
        int i;
        float chunk[512];

        for (i = 0; i < len; i++)
            chunk[i] = (float)vec[pos + i] / 32768.0f;
        got = fldi_contestia_rx_feed(m, chunk, len, text + total,
            cap - total);
        if (got < 0)
            return -1;
        if (got > fldi_contestia_rx_max_chars(m, len))
            *span_ok = 0;
        total += got;
        pos += len;
    }
    return total;
}

static int find_sub(const char *hay, int hlen,
    const unsigned char *nd, int nlen)
{
    int i;

    if (nlen == 0)
        return 0;
    for (i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, nd, (size_t)nlen) == 0)
            return i;
    }
    return -1;
}

static void check_rx_mid(const char *tag, const char *got, int ngot,
    int exp_n, const unsigned char *msg, int msglen, int trim,
    int bps)
{
    int loc = find_sub(got, ngot, msg + trim, msglen - trim);
    int dn = ngot >= exp_n ? ngot - exp_n : exp_n - ngot;

    if (loc < 0 || dn > bps) {
        int i;

        check(tag, 0);
        printf("%s got %d chars (want %d): [", tag, ngot, exp_n);
        for (i = 0; i < ngot; i++)
            printf("%02x ", (unsigned char)got[i]);
        printf("]\n");
        return;
    }
    check(tag, 1);
}

typedef struct {
    const char *tag;
    int tones;
    int bw;
    const int16_t *vec;
    int vec_n;
    int vec_txn;
    const unsigned char *msg;
    int msg_n;
    const unsigned char *dec;
    int dec_n;
    const unsigned char *rx;
    int rx_n;
    const unsigned char *fl;
    int fl_n;
    int rev;
    int bit8;
    int start_tones;
    int smargin;
    int sinteg;
    int bps;
    int rx_trim;
    int fl_trim;
} contestia_case;

#define CTY_CASE(tag_, t_, b_, msg_, dec_, rx_, fl_, rev_, \
    bit8_, st_, sm_, si_, bps_, rtrim_, ftrim_) \
    { tag_, t_, b_, NULL, 0, 0, msg_, 0, dec_, 0, rx_, 0, fl_, 0, \
      rev_, bit8_, st_, sm_, si_, bps_, rtrim_, ftrim_ }

static contestia_case cases[] = {
    CTY_CASE("def", 8, 500, cty_msg_def,
        cty_msg_def, cty_rx_def, cty_fl_def, 0, 1, 1, 8, 4, 3,
        0, 0),
    CTY_CASE("alt", 32, 1000, cty_msg_alt,
        cty_msg_alt, cty_rx_alt, cty_fl_alt, 0, 1, 1, 8, 4, 5,
        0, 0),
    CTY_CASE("rev", 8, 500, cty_msg_rev,
        cty_msg_rev, cty_rx_rev, cty_fl_rev, 1, 1, 1, 8, 4, 3,
        0, 0),
    CTY_CASE("x8bit", 8, 500, cty_msg_x8bit,
        cty_msg_x8bit_dec, cty_rx_x8bit, cty_fl_x8bit, 0, 0, 1,
        8, 4, 3, 0, 1),
    CTY_CASE("notones", 8, 500, cty_msg_notones,
        cty_msg_notones, cty_rx_notones, cty_fl_notones, 0, 1,
        0, 8, 4, 3, 0, 0),
    CTY_CASE("sync", 8, 500, cty_msg_sync,
        cty_msg_sync, cty_rx_sync, cty_fl_sync, 0, 1, 1, 4, 2,
        3, 1, 1),
    CTY_CASE("ms1_0", 4, 125, cty_msg_ms1_0,
        cty_msg_ms1_0, cty_rx_ms1_0, cty_fl_ms1_0, 0, 1, 1, 8,
        4, 2, 0, 0),
    CTY_CASE("ms1_1", 4, 250, cty_msg_ms1_1,
        cty_msg_ms1_1, cty_rx_ms1_1, cty_fl_ms1_1, 0, 1, 1, 8,
        4, 2, 0, 0),
    CTY_CASE("ms1_2", 4, 500, cty_msg_ms1_2,
        cty_msg_ms1_2, cty_rx_ms1_2, cty_fl_ms1_2, 0, 1, 1, 8,
        4, 2, 0, 0),
    CTY_CASE("ms1_3", 4, 1000, cty_msg_ms1_3,
        cty_msg_ms1_3, cty_rx_ms1_3, cty_fl_ms1_3, 0, 1, 1, 8,
        4, 2, 0, 0),
    CTY_CASE("ms1_4", 4, 2000, cty_msg_ms1_4,
        cty_msg_ms1_4, cty_rx_ms1_4, cty_fl_ms1_4, 0, 1, 1, 8,
        4, 2, 0, 0),
    CTY_CASE("ms2_0", 8, 125, cty_msg_ms2_0,
        cty_msg_ms2_0, cty_rx_ms2_0, cty_fl_ms2_0, 0, 1, 1, 8,
        4, 3, 0, 0),
    CTY_CASE("ms2_1", 8, 250, cty_msg_ms2_1,
        cty_msg_ms2_1, cty_rx_ms2_1, cty_fl_ms2_1, 0, 1, 1, 8,
        4, 3, 0, 0),
    CTY_CASE("ms2_2", 8, 500, cty_msg_ms2_2,
        cty_msg_ms2_2, cty_rx_ms2_2, cty_fl_ms2_2, 0, 1, 1, 8,
        4, 3, 0, 0),
    CTY_CASE("ms2_3", 8, 1000, cty_msg_ms2_3,
        cty_msg_ms2_3, cty_rx_ms2_3, cty_fl_ms2_3, 0, 1, 1, 8,
        4, 3, 0, 0),
    CTY_CASE("ms2_4", 8, 2000, cty_msg_ms2_4,
        cty_msg_ms2_4, cty_rx_ms2_4, cty_fl_ms2_4, 0, 1, 1, 8,
        4, 3, 0, 0),
    CTY_CASE("ms3_1", 16, 250, cty_msg_ms3_1,
        cty_msg_ms3_1, cty_rx_ms3_1, cty_fl_ms3_1, 0, 1, 1, 8,
        4, 4, 0, 0),
    CTY_CASE("ms3_2", 16, 500, cty_msg_ms3_2,
        cty_msg_ms3_2, cty_rx_ms3_2, cty_fl_ms3_2, 0, 1, 1, 8,
        4, 4, 0, 0),
    CTY_CASE("ms3_3", 16, 1000, cty_msg_ms3_3,
        cty_msg_ms3_3, cty_rx_ms3_3, cty_fl_ms3_3, 0, 1, 1, 8,
        4, 4, 0, 0),
    CTY_CASE("ms3_4", 16, 2000, cty_msg_ms3_4,
        cty_msg_ms3_4, cty_rx_ms3_4, cty_fl_ms3_4, 0, 1, 1, 8,
        4, 4, 0, 0),
    CTY_CASE("ms4_3", 32, 1000, cty_msg_ms4_3,
        cty_msg_ms4_3, cty_rx_ms4_3, cty_fl_ms4_3, 0, 1, 1, 8,
        4, 5, 0, 0),
    CTY_CASE("ms4_4", 32, 2000, cty_msg_ms4_4,
        cty_msg_ms4_4, cty_rx_ms4_4, cty_fl_ms4_4, 0, 1, 1, 8,
        4, 5, 0, 0),
    CTY_CASE("ms5_2", 64, 500, cty_msg_ms5_2,
        cty_msg_ms5_2, cty_rx_ms5_2, cty_fl_ms5_2, 0, 1, 1, 8,
        4, 6, 0, 0),
    CTY_CASE("ms5_3", 64, 1000, cty_msg_ms5_3,
        cty_msg_ms5_3, cty_rx_ms5_3, cty_fl_ms5_3, 0, 1, 1, 8,
        4, 6, 0, 0),
    CTY_CASE("ms5_4", 64, 2000, cty_msg_ms5_4,
        cty_msg_ms5_4, cty_rx_ms5_4, cty_fl_ms5_4, 0, 1, 1, 8,
        4, 6, 0, 0),
};

#define CTY_COUNTS(i_, vec_, msg_, dec_, rx_, fl_) \
    cases[i_].vec = vec_; \
    cases[i_].vec_n = vec_##_n; \
    cases[i_].vec_txn = vec_##_txn; \
    cases[i_].msg_n = msg_##_n; \
    cases[i_].dec_n = dec_##_n; \
    cases[i_].rx_n = rx_##_n; \
    cases[i_].fl_n = fl_##_n

static void init_cases(void)
{
    CTY_COUNTS(0, cty_tx_def, cty_msg_def, cty_msg_def,
        cty_rx_def, cty_fl_def);
    CTY_COUNTS(1, cty_tx_alt, cty_msg_alt, cty_msg_alt,
        cty_rx_alt, cty_fl_alt);
    CTY_COUNTS(2, cty_tx_rev, cty_msg_rev, cty_msg_rev,
        cty_rx_rev, cty_fl_rev);
    CTY_COUNTS(3, cty_tx_x8bit, cty_msg_x8bit, cty_msg_x8bit_dec,
        cty_rx_x8bit, cty_fl_x8bit);
    CTY_COUNTS(4, cty_tx_notones, cty_msg_notones,
        cty_msg_notones, cty_rx_notones, cty_fl_notones);
    CTY_COUNTS(5, cty_tx_sync, cty_msg_sync, cty_msg_sync,
        cty_rx_sync, cty_fl_sync);
    CTY_COUNTS(6, cty_tx_ms1_0, cty_msg_ms1_0, cty_msg_ms1_0,
        cty_rx_ms1_0, cty_fl_ms1_0);
    CTY_COUNTS(7, cty_tx_ms1_1, cty_msg_ms1_1, cty_msg_ms1_1,
        cty_rx_ms1_1, cty_fl_ms1_1);
    CTY_COUNTS(8, cty_tx_ms1_2, cty_msg_ms1_2, cty_msg_ms1_2,
        cty_rx_ms1_2, cty_fl_ms1_2);
    CTY_COUNTS(9, cty_tx_ms1_3, cty_msg_ms1_3, cty_msg_ms1_3,
        cty_rx_ms1_3, cty_fl_ms1_3);
    CTY_COUNTS(10, cty_tx_ms1_4, cty_msg_ms1_4, cty_msg_ms1_4,
        cty_rx_ms1_4, cty_fl_ms1_4);
    CTY_COUNTS(11, cty_tx_ms2_0, cty_msg_ms2_0, cty_msg_ms2_0,
        cty_rx_ms2_0, cty_fl_ms2_0);
    CTY_COUNTS(12, cty_tx_ms2_1, cty_msg_ms2_1, cty_msg_ms2_1,
        cty_rx_ms2_1, cty_fl_ms2_1);
    CTY_COUNTS(13, cty_tx_ms2_2, cty_msg_ms2_2, cty_msg_ms2_2,
        cty_rx_ms2_2, cty_fl_ms2_2);
    CTY_COUNTS(14, cty_tx_ms2_3, cty_msg_ms2_3, cty_msg_ms2_3,
        cty_rx_ms2_3, cty_fl_ms2_3);
    CTY_COUNTS(15, cty_tx_ms2_4, cty_msg_ms2_4, cty_msg_ms2_4,
        cty_rx_ms2_4, cty_fl_ms2_4);
    CTY_COUNTS(16, cty_tx_ms3_1, cty_msg_ms3_1, cty_msg_ms3_1,
        cty_rx_ms3_1, cty_fl_ms3_1);
    CTY_COUNTS(17, cty_tx_ms3_2, cty_msg_ms3_2, cty_msg_ms3_2,
        cty_rx_ms3_2, cty_fl_ms3_2);
    CTY_COUNTS(18, cty_tx_ms3_3, cty_msg_ms3_3, cty_msg_ms3_3,
        cty_rx_ms3_3, cty_fl_ms3_3);
    CTY_COUNTS(19, cty_tx_ms3_4, cty_msg_ms3_4, cty_msg_ms3_4,
        cty_rx_ms3_4, cty_fl_ms3_4);
    CTY_COUNTS(20, cty_tx_ms4_3, cty_msg_ms4_3, cty_msg_ms4_3,
        cty_rx_ms4_3, cty_fl_ms4_3);
    CTY_COUNTS(21, cty_tx_ms4_4, cty_msg_ms4_4, cty_msg_ms4_4,
        cty_rx_ms4_4, cty_fl_ms4_4);
    CTY_COUNTS(22, cty_tx_ms5_2, cty_msg_ms5_2, cty_msg_ms5_2,
        cty_rx_ms5_2, cty_fl_ms5_2);
    CTY_COUNTS(23, cty_tx_ms5_3, cty_msg_ms5_3, cty_msg_ms5_3,
        cty_rx_ms5_3, cty_fl_ms5_3);
    CTY_COUNTS(24, cty_tx_ms5_4, cty_msg_ms5_4, cty_msg_ms5_4,
        cty_rx_ms5_4, cty_fl_ms5_4);
}

static void case_config(const contestia_case *c,
    fldi_contestia_config_t *cfg)
{
    fldi_contestia_default_config(cfg);
    cfg->tones = c->tones;
    cfg->bandwidth = c->bw;
    cfg->reverse = c->rev;
    cfg->bit8 = c->bit8;
    cfg->start_tones = c->start_tones;
    cfg->smargin = c->smargin;
    cfg->sinteg = c->sinteg;
}

static void test_config(void)
{
    fldi_contestia_config_t cfg;
    fldi_contestia_t *m;
    int span_before;

    fldi_contestia_default_config(&cfg);
    check("cfg-defaults",
        cfg.tones == 8 && cfg.bandwidth == 500 &&
        cfg.center_hz == 1500.0 && cfg.reverse == 0 &&
        cfg.smargin == 8 && cfg.sinteg == 4 &&
        cfg.start_tones == 1 && cfg.bit8 == 1 &&
        cfg.squelch_open == 1 && cfg.squelch_value == 5.0 &&
        cfg.txlevel_db == -3.0);
    check("native-rate", fldi_contestia_native_rate() == 8000);
    m = fldi_contestia_alloc(NULL);
    check("alloc-null", m != NULL);
    if (m == NULL)
        return;
    check("span-begin", fldi_contestia_tx_begin_span(m) == 8192);
    check("span-putc", fldi_contestia_tx_putc_span(m) > 0);
    check("span-idle", fldi_contestia_tx_idle_span(m) > 0);
    check("span-end", fldi_contestia_tx_end_span(m) > 0);
    check("span-null", fldi_contestia_tx_putc_span(NULL) == -1);
    check("rxmax-null",
        fldi_contestia_rx_max_chars(NULL, 512) == -1);
    check("rxmax-neg", fldi_contestia_rx_max_chars(m, -1) == -1);
    check("flmax-null",
        fldi_contestia_rx_flush_max_chars(NULL) == -1);
    span_before = fldi_contestia_tx_putc_span(m);
    cfg.tones = 3;
    check("cfg-bad-tone-alloc",
        fldi_contestia_alloc(&cfg) == NULL);
    check("cfg-bad-tone-apply",
        fldi_contestia_apply_config(m, &cfg) == -1);
    fldi_contestia_default_config(&cfg);
    cfg.bandwidth = 300;
    check("cfg-bad-bw",
        fldi_contestia_apply_config(m, &cfg) == -1);
    fldi_contestia_default_config(&cfg);
    cfg.center_hz = 0.0;
    check("cfg-bad-center",
        fldi_contestia_apply_config(m, &cfg) == -1);
    fldi_contestia_default_config(&cfg);
    cfg.smargin = 0;
    check("cfg-bad-smargin",
        fldi_contestia_apply_config(m, &cfg) == -1);
    fldi_contestia_default_config(&cfg);
    cfg.txlevel_db = HUGE_VAL;
    check("cfg-bad-txlevel",
        fldi_contestia_apply_config(m, &cfg) == -1);
    check("cfg-state-kept",
        fldi_contestia_tx_putc_span(m) == span_before);
    fldi_contestia_default_config(&cfg);
    cfg.tones = 16;
    cfg.bandwidth = 1000;
    cfg.start_tones = 0;
    check("cfg-apply-ok",
        fldi_contestia_apply_config(m, &cfg) == 0);
    check("span-begin-none",
        fldi_contestia_tx_begin_span(m) == 0);
    fldi_contestia_free(m);
    fldi_contestia_free(NULL);
}

static void test_tx_api(void)
{
    fldi_contestia_t *m = fldi_contestia_alloc(NULL);
    float out[1024];

    if (m == NULL) {
        check("txapi-alloc", 0);
        return;
    }
    check("txapi-putc-early",
        fldi_contestia_tx_putc(m, 'A', out, 1024) == -1);
    check("txapi-idle-early",
        fldi_contestia_tx_idle(m, out, 1024) == -1);
    check("txapi-end-early",
        fldi_contestia_tx_end(m, out, 1024) == -1);
    check("txapi-begin-null",
        fldi_contestia_tx_begin(m, NULL, 16) == -1);
    check("txapi-begin-neg",
        fldi_contestia_tx_begin(m, out, -1) == -1);
    check("txapi-begin-trunc",
        fldi_contestia_tx_begin(m, out, 100) == -2);
    check("txapi-putc-neg",
        fldi_contestia_tx_putc(m, -1, out, 1024) == -1);
    check("txapi-putc-big",
        fldi_contestia_tx_putc(m, 256, out, 1024) == -1);
    {
        int n = fldi_contestia_tx_idle(m, out, 1024);

        check("txapi-idle-ok", n >= 0 &&
            n <= fldi_contestia_tx_idle_span(m));
    }
    {
        int n = fldi_contestia_tx_end(m, out, 64);

        check("txapi-end-trunc", n == -2);
    }
    fldi_contestia_free(m);
}

static void test_rx_api(void)
{
    fldi_contestia_t *m = fldi_contestia_alloc(NULL);
    float chunk[512];
    char text[64];

    if (m == NULL) {
        check("rxapi-alloc", 0);
        return;
    }
    memset(chunk, 0, sizeof(chunk));
    check("rxapi-null-samples",
        fldi_contestia_rx_feed(m, NULL, 16, text, 64) == -1);
    check("rxapi-null-out",
        fldi_contestia_rx_feed(m, chunk, 16, NULL, 16) == -1);
    check("rxapi-neg-n",
        fldi_contestia_rx_feed(m, chunk, -1, text, 64) == -1);
    check("rxapi-flush-null",
        fldi_contestia_rx_flush(m, NULL, 16) == -1);
    fldi_contestia_reset_rx(m);
    fldi_contestia_reset_rx(NULL);
    fldi_contestia_free(m);
}

static void test_tx(void)
{
    size_t ci;

    for (ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ci++) {
        const contestia_case *c = &cases[ci];
        fldi_contestia_config_t cfg;
        fldi_contestia_t *m;
        float *out;
        int cap, n;
        char tag[64];

        case_config(c, &cfg);
        m = fldi_contestia_alloc(&cfg);
        snprintf(tag, sizeof(tag), "tx-%s-alloc", c->tag);
        check(tag, m != NULL);
        if (m == NULL)
            continue;
        cap = fldi_contestia_tx_begin_span(m) +
            fldi_contestia_tx_putc_span(m) * c->msg_n +
            fldi_contestia_tx_end_span(m);
        out = (float *)malloc((size_t)cap * sizeof(*out));
        if (out == NULL) {
            snprintf(tag, sizeof(tag), "tx-%s-mem", c->tag);
            check(tag, 0);
            fldi_contestia_free(m);
            continue;
        }
        n = tx_text(m, c->msg, c->msg_n, out, cap);
        snprintf(tag, sizeof(tag), "tx-%s-count", c->tag);
        check(tag, n == c->vec_txn);
        if (n == c->vec_txn) {
            float worst = max_abs_diff(out, c->vec, n);

            snprintf(tag, sizeof(tag), "tx-%s-samples", c->tag);
            if (worst >= TEST_TOL)
                printf("%s worst=%.3e\n", tag, worst);
            check(tag, worst < TEST_TOL);
        }
        snprintf(tag, sizeof(tag), "tx-%s-span", c->tag);
        check(tag, n >= 0 && n <= cap);
        free(out);
        fldi_contestia_free(m);
    }
}

static void test_rx(void)
{
    size_t ci;

    for (ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ci++) {
        const contestia_case *c = &cases[ci];
        fldi_contestia_config_t cfg;
        fldi_contestia_t *m;
        char text[2048];
        int nchars, span_ok;
        char tag[64];

        case_config(c, &cfg);
        m = fldi_contestia_alloc(&cfg);
        snprintf(tag, sizeof(tag), "rx-%s-alloc", c->tag);
        check(tag, m != NULL);
        if (m == NULL)
            continue;
        memset(text, 0, sizeof(text));
        nchars = rx_audio(m, c->vec, c->vec_n, text,
            (int)sizeof(text) - 1, &span_ok);
        snprintf(tag, sizeof(tag), "rx-%s-feed", c->tag);
        check(tag, nchars >= 0);
        snprintf(tag, sizeof(tag), "rx-%s-span", c->tag);
        check(tag, span_ok);
        if (nchars >= 0) {
            snprintf(tag, sizeof(tag), "rx-%s-mid", c->tag);
            check_rx_mid(tag, text, nchars, c->rx_n, c->dec,
                c->dec_n, c->rx_trim, c->bps);
        }
        fldi_contestia_free(m);
    }
}

static void test_flush(void)
{
    size_t ci;

    for (ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ci++) {
        const contestia_case *c = &cases[ci];
        fldi_contestia_config_t cfg;
        fldi_contestia_t *m;
        char text[2048];
        int nchars, span_ok, got;
        char tag[64];

        case_config(c, &cfg);
        m = fldi_contestia_alloc(&cfg);
        snprintf(tag, sizeof(tag), "fl-%s-alloc", c->tag);
        check(tag, m != NULL);
        if (m == NULL)
            continue;
        memset(text, 0, sizeof(text));
        nchars = rx_audio(m, c->vec, c->vec_txn, text,
            (int)sizeof(text) - 1, &span_ok);
        snprintf(tag, sizeof(tag), "fl-%s-feed", c->tag);
        check(tag, nchars >= 0 && span_ok);
        if (nchars < 0) {
            fldi_contestia_free(m);
            continue;
        }
        got = fldi_contestia_rx_flush(m, text + nchars,
            (int)sizeof(text) - 1 - nchars);
        snprintf(tag, sizeof(tag), "fl-%s-ok", c->tag);
        check(tag, got >= 0 &&
            got <= fldi_contestia_rx_flush_max_chars(m));
        if (got >= 0) {
            nchars += got;
            snprintf(tag, sizeof(tag), "fl-%s-mid", c->tag);
            check_rx_mid(tag, text, nchars, c->fl_n, c->dec,
                c->dec_n, c->fl_trim, c->bps);
        }
        fldi_contestia_free(m);
    }
}

static void test_loopback(void)
{
    fldi_contestia_config_t cfg;
    fldi_contestia_t *tx, *rx;
    const char *msg = "QUICK CHECK 456?";
    int msglen = (int)strlen(msg);
    float *audio;
    int cap, n, nchars;
    char text[1024];

    fldi_contestia_default_config(&cfg);
    tx = fldi_contestia_alloc(&cfg);
    rx = fldi_contestia_alloc(&cfg);
    check("loop-alloc", tx != NULL && rx != NULL);
    if (tx == NULL || rx == NULL) {
        fldi_contestia_free(tx);
        fldi_contestia_free(rx);
        return;
    }
    cap = fldi_contestia_tx_begin_span(tx) +
        fldi_contestia_tx_putc_span(tx) * msglen +
        fldi_contestia_tx_end_span(tx);
    audio = (float *)malloc((size_t)cap * sizeof(*audio));
    if (audio == NULL) {
        check("loop-mem", 0);
        fldi_contestia_free(tx);
        fldi_contestia_free(rx);
        return;
    }
    n = tx_text(tx, (const unsigned char *)msg, msglen, audio,
        cap);
    check("loop-tx", n > 0);
    memset(text, 0, sizeof(text));
    {
        int pos = 0, total = 0, got = 0;

        while (pos < n) {
            int len = n - pos > 512 ? 512 : n - pos;

            got = fldi_contestia_rx_feed(rx, audio + pos, len,
                text + total,
                (int)sizeof(text) - 1 - total);
            if (got < 0)
                break;
            total += got;
            pos += len;
        }
        if (got >= 0) {
            got = fldi_contestia_rx_flush(rx, text + total,
                (int)sizeof(text) - 1 - total);
            if (got >= 0)
                total += got;
        }
        nchars = got < 0 ? -1 : total;
    }
    check("loop-rx", nchars > 0);
    if (nchars > 0)
        check("loop-mid",
            find_sub(text, nchars, (const unsigned char *)msg,
                msglen) >= 0);
    free(audio);
    fldi_contestia_free(tx);
    fldi_contestia_free(rx);
}

static int load_vectors(void)
{
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_def.wav",
            cty_tx_def_rate, &cty_tx_def, &cty_tx_def_n) != 0) {
        printf("cannot load cty_tx_def.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_alt.wav",
            cty_tx_alt_rate, &cty_tx_alt, &cty_tx_alt_n) != 0) {
        printf("cannot load cty_tx_alt.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_rev.wav",
            cty_tx_rev_rate, &cty_tx_rev, &cty_tx_rev_n) != 0) {
        printf("cannot load cty_tx_rev.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_x8bit.wav",
            cty_tx_x8bit_rate, &cty_tx_x8bit, &cty_tx_x8bit_n) != 0) {
        printf("cannot load cty_tx_x8bit.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_notones.wav",
            cty_tx_notones_rate, &cty_tx_notones, &cty_tx_notones_n) != 0) {
        printf("cannot load cty_tx_notones.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_sync.wav",
            cty_tx_sync_rate, &cty_tx_sync, &cty_tx_sync_n) != 0) {
        printf("cannot load cty_tx_sync.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms1_0.wav",
            cty_tx_ms1_0_rate, &cty_tx_ms1_0, &cty_tx_ms1_0_n) != 0) {
        printf("cannot load cty_tx_ms1_0.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms1_1.wav",
            cty_tx_ms1_1_rate, &cty_tx_ms1_1, &cty_tx_ms1_1_n) != 0) {
        printf("cannot load cty_tx_ms1_1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms1_2.wav",
            cty_tx_ms1_2_rate, &cty_tx_ms1_2, &cty_tx_ms1_2_n) != 0) {
        printf("cannot load cty_tx_ms1_2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms1_3.wav",
            cty_tx_ms1_3_rate, &cty_tx_ms1_3, &cty_tx_ms1_3_n) != 0) {
        printf("cannot load cty_tx_ms1_3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms1_4.wav",
            cty_tx_ms1_4_rate, &cty_tx_ms1_4, &cty_tx_ms1_4_n) != 0) {
        printf("cannot load cty_tx_ms1_4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms2_0.wav",
            cty_tx_ms2_0_rate, &cty_tx_ms2_0, &cty_tx_ms2_0_n) != 0) {
        printf("cannot load cty_tx_ms2_0.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms2_1.wav",
            cty_tx_ms2_1_rate, &cty_tx_ms2_1, &cty_tx_ms2_1_n) != 0) {
        printf("cannot load cty_tx_ms2_1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms2_2.wav",
            cty_tx_ms2_2_rate, &cty_tx_ms2_2, &cty_tx_ms2_2_n) != 0) {
        printf("cannot load cty_tx_ms2_2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms2_3.wav",
            cty_tx_ms2_3_rate, &cty_tx_ms2_3, &cty_tx_ms2_3_n) != 0) {
        printf("cannot load cty_tx_ms2_3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms2_4.wav",
            cty_tx_ms2_4_rate, &cty_tx_ms2_4, &cty_tx_ms2_4_n) != 0) {
        printf("cannot load cty_tx_ms2_4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms3_1.wav",
            cty_tx_ms3_1_rate, &cty_tx_ms3_1, &cty_tx_ms3_1_n) != 0) {
        printf("cannot load cty_tx_ms3_1.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms3_2.wav",
            cty_tx_ms3_2_rate, &cty_tx_ms3_2, &cty_tx_ms3_2_n) != 0) {
        printf("cannot load cty_tx_ms3_2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms3_3.wav",
            cty_tx_ms3_3_rate, &cty_tx_ms3_3, &cty_tx_ms3_3_n) != 0) {
        printf("cannot load cty_tx_ms3_3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms3_4.wav",
            cty_tx_ms3_4_rate, &cty_tx_ms3_4, &cty_tx_ms3_4_n) != 0) {
        printf("cannot load cty_tx_ms3_4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms4_3.wav",
            cty_tx_ms4_3_rate, &cty_tx_ms4_3, &cty_tx_ms4_3_n) != 0) {
        printf("cannot load cty_tx_ms4_3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms4_4.wav",
            cty_tx_ms4_4_rate, &cty_tx_ms4_4, &cty_tx_ms4_4_n) != 0) {
        printf("cannot load cty_tx_ms4_4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms5_2.wav",
            cty_tx_ms5_2_rate, &cty_tx_ms5_2, &cty_tx_ms5_2_n) != 0) {
        printf("cannot load cty_tx_ms5_2.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms5_3.wav",
            cty_tx_ms5_3_rate, &cty_tx_ms5_3, &cty_tx_ms5_3_n) != 0) {
        printf("cannot load cty_tx_ms5_3.wav: %s\n",
            wav_last_error());
        return -1;
    }
    if (wav_load_s16(FLDIGI_VECTORS_DIR, "cty_tx_ms5_4.wav",
            cty_tx_ms5_4_rate, &cty_tx_ms5_4, &cty_tx_ms5_4_n) != 0) {
        printf("cannot load cty_tx_ms5_4.wav: %s\n",
            wav_last_error());
        return -1;
    }
    return 0;
}

int main(void)
{
    if (load_vectors() != 0)
        return 1;

    init_cases();
    test_config();
    test_tx_api();
    test_rx_api();
    test_tx();
    test_rx();
    test_flush();
    test_loopback();
    if (fails)
        printf("%d FAILURES\n", fails);
    else
        printf("all contestia tests passed\n");
    return fails != 0;
}
