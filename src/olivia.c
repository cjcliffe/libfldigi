/* Copyright (c) 2006-2010 Dave Freese, W1HKJ.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Olivia modem, ported from FLDigi 4.1.23: src/olivia/olivia.cxx
 * with the shared Jalocha core in pj_core.c.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/olivia.h>

#include "pj_core.h"

#define OLIVIA_RATE 8000.0
#define OLIVIA_TONE_DUR 8192
#define OLIVIA_SR4 2048
#define OLIVIA_RX_BLOCK 512
#define OLIVIA_MPI 3.14159265358979323846
#define OLIVIA_SIGLIMIT 0.95

struct fldi_olivia {
    int tones;
    int bandwidth;
    double center_hz;
    int reverse;
    int smargin;
    int sinteg;
    int start_tones;
    int bit8;
    int squelch_open;
    double squelch_value;
    double txlevel_db;
    int configured;
    int tx_active;
    int escape;
    double tone_bw;
    double ampshape[OLIVIA_SR4];
    double tonebuff[OLIVIA_TONE_DUR];
    double preamblephase;
    double rx_scratch[OLIVIA_RX_BLOCK];
    double *tx_scratch;
    pj_tx_t tx;
    pj_rx_t rx;
};

void fldi_olivia_default_config(fldi_olivia_config_t *cfg)
{
    cfg->tones = 8;
    cfg->bandwidth = 500;
    cfg->center_hz = 1500.0;
    cfg->reverse = 0;
    cfg->smargin = 8;
    cfg->sinteg = 4;
    cfg->start_tones = 1;
    cfg->bit8 = 1;
    cfg->squelch_open = 1;
    cfg->squelch_value = 5.0;
    cfg->txlevel_db = -3.0;
}

int fldi_olivia_native_rate(void)
{
    return 8000;
}

static int valid_config(const fldi_olivia_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->tones != 4 && cfg->tones != 8 && cfg->tones != 16 &&
        cfg->tones != 32 && cfg->tones != 64)
        return 0;
    if (cfg->bandwidth != 125 && cfg->bandwidth != 250 &&
        cfg->bandwidth != 500 && cfg->bandwidth != 1000 &&
        cfg->bandwidth != 2000)
        return 0;
    if (!isfinite(cfg->center_hz) || cfg->center_hz <= 0.0)
        return 0;
    if (cfg->smargin < 1 || cfg->sinteg < 1)
        return 0;
    if (!isfinite(cfg->squelch_value))
        return 0;
    if (!isfinite(cfg->txlevel_db))
        return 0;
    return 1;
}

static double olivia_squelch_threshold(const fldi_olivia_t *m)
{
    double t;

    if (m->squelch_open)
        return 0.0;
    t = m->squelch_value / 5.0 + 3.0;
    if (t < 0.0)
        t = 0.0;
    if (t > 90.0)
        t = 90.0;
    return t;
}

static void olivia_shape_ampshape(fldi_olivia_t *m)
{
    int i;

    for (i = 0; i < OLIVIA_SR4; i++)
        m->ampshape[i] = 1.0;
    for (i = 0; i < OLIVIA_SR4 / 8; i++)
        m->ampshape[i] = m->ampshape[OLIVIA_SR4 - 1 - i] =
            0.5 * (1.0 - cos(OLIVIA_MPI * (double)i /
                (double)(OLIVIA_SR4 / 8)));
}

static int olivia_build(fldi_olivia_t *m,
    const fldi_olivia_config_t *cfg)
{
    double fc_double, tx_fcm, rx_fcm, rx_fcm_stale;
    int fc_int;

    m->tones = cfg->tones;
    m->bandwidth = cfg->bandwidth;
    m->center_hz = cfg->center_hz;
    m->reverse = cfg->reverse ? 1 : 0;
    m->smargin = cfg->smargin;
    m->sinteg = cfg->sinteg;
    m->start_tones = cfg->start_tones ? 1 : 0;
    m->bit8 = cfg->bit8 ? 1 : 0;
    m->squelch_open = cfg->squelch_open ? 1 : 0;
    m->squelch_value = cfg->squelch_value;
    m->txlevel_db = cfg->txlevel_db;
    fc_double = (double)m->bandwidth *
        (1.0 - 0.5 / (double)m->tones) / 2.0;
    fc_int = (int)fc_double;
    if (m->reverse) {
        tx_fcm = (m->center_hz + fc_double) / 500.0;
        rx_fcm = (m->center_hz + (double)fc_int) / 500.0;
        rx_fcm_stale = (1000.0 + (double)fc_int) / 500.0;
    } else {
        tx_fcm = (m->center_hz - fc_double) / 500.0;
        rx_fcm = (m->center_hz - (double)fc_int) / 500.0;
        rx_fcm_stale = (1000.0 - (double)fc_int) / 500.0;
    }
    m->tx.contestia = 0;
    m->tx.tones = (size_t)m->tones;
    m->tx.bandwidth = (size_t)m->bandwidth;
    m->tx.sample_rate = OLIVIA_RATE;
    m->tx.output_sample_rate = OLIVIA_RATE;
    m->tx.fcm = (float)tx_fcm;
    m->tx.reverse = m->reverse;
    if (pj_tx_preset(&m->tx) < 0)
        return -1;
    m->rx.contestia = 0;
    m->rx.tones = (size_t)m->tones;
    m->rx.bandwidth = (size_t)m->bandwidth;
    m->rx.sync_margin = (size_t)m->smargin;
    m->rx.sync_integ_len = (size_t)m->sinteg;
    m->rx.sync_threshold = olivia_squelch_threshold(m);
    m->rx.sample_rate = OLIVIA_RATE;
    m->rx.input_sample_rate = OLIVIA_RATE;
    m->rx.reverse = m->reverse;
    /* Upstream init presets the receiver twice: restart runs
     * with the modem default center, then the first receive
     * call re-presets with the configured center. The first
     * pass can clamp the sync margin and the second keeps
     * it, so both run here. */
    m->rx.fcm = (float)rx_fcm_stale;
    if (pj_rx_preset(&m->rx) < 0)
        return -1;
    m->rx.fcm = (float)rx_fcm;
    if (pj_rx_preset(&m->rx) < 0)
        return -1;
    m->tone_bw =
        (double)(m->tx.bandwidth - m->tx.bandwidth / m->tx.tones);
    free(m->tx_scratch);
    m->tx_scratch = (double *)malloc(
        m->tx.max_output_len * sizeof(*m->tx_scratch));
    if (m->tx_scratch == NULL)
        return -1;
    m->tx_active = 0;
    m->configured = 1;
    return 0;
}

fldi_olivia_t *fldi_olivia_alloc(const fldi_olivia_config_t *cfg)
{
    fldi_olivia_config_t actual;
    fldi_olivia_t *m;

    if (cfg == NULL) {
        fldi_olivia_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_olivia_t *)malloc(sizeof(*m));
    if (m == NULL)
        return NULL;
    memset(m, 0, sizeof(*m));
    olivia_shape_ampshape(m);
    pj_tx_init(&m->tx);
    pj_rx_init(&m->rx);
    if (olivia_build(m, cfg) != 0) {
        pj_tx_free(&m->tx);
        pj_rx_free(&m->rx);
        free(m->tx_scratch);
        free(m);
        return NULL;
    }
    return m;
}

void fldi_olivia_free(fldi_olivia_t *m)
{
    if (m == NULL)
        return;
    pj_tx_free(&m->tx);
    pj_rx_free(&m->rx);
    free(m->tx_scratch);
    free(m);
}

int fldi_olivia_apply_config(fldi_olivia_t *m,
    const fldi_olivia_config_t *cfg)
{
    if (m == NULL || !valid_config(cfg))
        return -1;
    m->configured = 0;
    if (olivia_build(m, cfg) != 0)
        return -1;
    return 0;
}

void fldi_olivia_reset_rx(fldi_olivia_t *m)
{
    if (m == NULL || !m->configured)
        return;
    pj_rx_reset(&m->rx);
    m->escape = 0;
}

static int olivia_unescape(fldi_olivia_t *m, int c)
{
    if (!m->bit8)
        return c;
    if (m->escape) {
        m->escape = 0;
        return c + 128;
    }
    if (c == 127) {
        m->escape = 1;
        return -1;
    }
    return c;
}

int fldi_olivia_rx_feed(fldi_olivia_t *m, const float *samples,
    int n, char *out, int cap)
{
    int pos = 0, total = 0;

    if (m == NULL || !m->configured || n < 0 || cap < 0)
        return -1;
    if (n > 0 && samples == NULL)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    m->rx.sync_threshold = olivia_squelch_threshold(m);
    while (pos < n) {
        int len = n - pos > OLIVIA_RX_BLOCK ?
            OLIVIA_RX_BLOCK : n - pos;
        int i;
        uint8_t ch;

        for (i = 0; i < len; i++)
            m->rx_scratch[i] = (double)samples[pos + i];
        if (pj_rx_process(&m->rx, m->rx_scratch,
            (size_t)len) < 0)
            return -1;
        while (pj_rx_getchar(&m->rx, &ch) > 0) {
            int c = olivia_unescape(m, ch);

            if (c == -1 || c <= 7)
                continue;
            if (total < cap)
                out[total++] = (char)c;
            else
                total++;
        }
        pos += len;
    }
    if (total > cap)
        return -2;
    return total;
}

int fldi_olivia_rx_max_chars(const fldi_olivia_t *m, int n)
{
    size_t window, separ, bps, windows, chars;

    if (m == NULL || !m->configured || n < 0)
        return -1;
    window = m->rx.input_processor.window_len;
    separ = m->rx.demodulator.symbol_separ;
    bps = m->rx.bits_per_symbol;
    windows = ((size_t)n + 2 + window - 1) / window;
    chars = 2 * bps * (window / separ) * windows;
    if (chars > 1023)
        chars = 1023;
    return (int)chars;
}

int fldi_olivia_rx_flush(fldi_olivia_t *m, char *out, int cap)
{
    int total = 0;
    uint8_t ch;

    if (m == NULL || !m->configured || cap < 0)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    pj_rx_flush(&m->rx);
    while (pj_rx_getchar(&m->rx, &ch) > 0) {
        if (total < cap)
            out[total++] = (char)ch;
        else
            total++;
    }
    if (total > cap)
        return -2;
    return total;
}

int fldi_olivia_rx_flush_max_chars(const fldi_olivia_t *m)
{
    size_t window, separ, bps, iters, chars, flush_len;

    if (m == NULL || !m->configured)
        return -1;
    window = m->rx.input_processor.window_len;
    separ = m->rx.demodulator.symbol_separ;
    bps = m->rx.bits_per_symbol;
    flush_len = separ * m->rx.symbols_per_block *
        m->rx.sync_integ_len * 2;
    iters = (flush_len + window - 1) / window;
    chars = (2 + iters) * 2 * bps * (window / separ);
    if (chars > 1023)
        chars = 1023;
    return (int)chars;
}

typedef struct {
    float *p;
    int cap;
    int n;
    int trunc;
} olivia_txout;

static int olivia_tx_prep(fldi_olivia_t *m, float *out, int cap,
    olivia_txout *t)
{
    if (m == NULL || !m->configured || cap < 0)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    t->p = out;
    t->cap = cap;
    t->n = 0;
    t->trunc = 0;
    return 0;
}

static void olivia_emit(fldi_olivia_t *m, olivia_txout *t,
    const double *s, int n)
{
    double mult = pow(10.0, m->txlevel_db / 20.0);
    int i;

    if (mult > OLIVIA_SIGLIMIT)
        mult = OLIVIA_SIGLIMIT;
    for (i = 0; i < n; i++) {
        double v = s[i] * mult;

        if (v > OLIVIA_SIGLIMIT)
            v = OLIVIA_SIGLIMIT;
        if (v < -OLIVIA_SIGLIMIT)
            v = -OLIVIA_SIGLIMIT;
        if (t->n < t->cap)
            t->p[t->n++] = (float)v;
        else
            t->trunc = 1;
    }
}

static void olivia_emit_block(fldi_olivia_t *m, olivia_txout *t)
{
    int n = pj_tx_output(&m->tx, m->tx_scratch);

    if (n > 0)
        olivia_emit(m, t, m->tx_scratch, n);
}

static double olivia_nco(fldi_olivia_t *m, double freq)
{
    m->preamblephase += 2.0 * OLIVIA_MPI * freq / OLIVIA_RATE;
    if (m->preamblephase > OLIVIA_MPI)
        m->preamblephase -= 2.0 * OLIVIA_MPI;
    return cos(m->preamblephase);
}

static void olivia_send_tones(fldi_olivia_t *m, olivia_txout *t)
{
    double freqa, freqb;
    int i;

    if (!m->start_tones)
        return;
    if (m->reverse) {
        freqa = m->center_hz + m->tone_bw / 2.0;
        freqb = m->center_hz - m->tone_bw / 2.0;
    } else {
        freqa = m->center_hz - m->tone_bw / 2.0;
        freqb = m->center_hz + m->tone_bw / 2.0;
    }
    m->preamblephase = 0.0;
    for (i = 0; i < OLIVIA_SR4; i++)
        m->tonebuff[2 * OLIVIA_SR4 + i] = m->tonebuff[i] =
            olivia_nco(m, freqa) * m->ampshape[i];
    m->preamblephase = 0.0;
    for (i = 0; i < OLIVIA_SR4; i++)
        m->tonebuff[3 * OLIVIA_SR4 + i] =
            m->tonebuff[OLIVIA_SR4 + i] =
            olivia_nco(m, freqb) * m->ampshape[i];
    olivia_emit(m, t, m->tonebuff, OLIVIA_TONE_DUR);
}

static void olivia_tx_restart(fldi_olivia_t *m)
{
    size_t i;

    pj_fifo8_reset(&m->tx.input);
    m->tx.symbol_ptr = 0;
    m->tx.state = 0;
    pj_conv_reset(&m->tx.converter);
    m->tx.modulator.symbol_phase = 0;
    m->tx.modulator.tap_ptr = 0;
    for (i = 0; i < m->tx.modulator.symbol_len; i++)
        m->tx.modulator.out_tap[i] = 0.0;
}

int fldi_olivia_tx_begin(fldi_olivia_t *m, float *out, int cap)
{
    olivia_txout t;

    if (olivia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    olivia_tx_restart(m);
    pj_rand_init(&m->tx.modulator.rand);
    pj_tx_start(&m->tx);
    m->escape = 0;
    olivia_send_tones(m, &t);
    pj_tx_putchar(&m->tx, 0);
    m->tx_active = 1;
    return t.trunc ? -2 : t.n;
}

int fldi_olivia_tx_putc(fldi_olivia_t *m, int c, float *out,
    int cap)
{
    olivia_txout t;

    if (olivia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active || c < 0 || c > 255)
        return -1;
    while (pj_tx_ready(&m->tx) >= m->tx.bits_per_symbol)
        olivia_emit_block(m, &t);
    if (c > 127) {
        if (m->bit8) {
            pj_tx_putchar(&m->tx, 127);
            pj_tx_putchar(&m->tx, (uint8_t)(c & 127));
        } else {
            pj_tx_putchar(&m->tx, (uint8_t)'.');
        }
    } else {
        pj_tx_putchar(&m->tx, (uint8_t)c);
    }
    olivia_emit_block(m, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_olivia_tx_idle(fldi_olivia_t *m, float *out, int cap)
{
    olivia_txout t;

    if (olivia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active)
        return -1;
    if (pj_tx_ready(&m->tx) < m->tx.bits_per_symbol)
        pj_tx_putchar(&m->tx, 0);
    olivia_emit_block(m, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_olivia_tx_end(fldi_olivia_t *m, float *out, int cap)
{
    olivia_txout t;
    double zeros[OLIVIA_RX_BLOCK];
    int i;

    if (olivia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active)
        return -1;
    pj_tx_stop(&m->tx);
    while (pj_tx_running(&m->tx))
        olivia_emit_block(m, &t);
    olivia_send_tones(m, &t);
    for (i = 0; i < OLIVIA_RX_BLOCK; i++)
        zeros[i] = 0.0;
    olivia_emit(m, &t, zeros, OLIVIA_RX_BLOCK);
    m->tx_active = 0;
    return t.trunc ? -2 : t.n;
}

int fldi_olivia_tx_begin_span(const fldi_olivia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return m->start_tones ? OLIVIA_TONE_DUR : 0;
}

int fldi_olivia_tx_putc_span(const fldi_olivia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return (int)((m->tx.symbols_per_block + 1) *
        m->tx.max_output_len);
}

int fldi_olivia_tx_idle_span(const fldi_olivia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return (int)m->tx.max_output_len;
}

int fldi_olivia_tx_end_span(const fldi_olivia_t *m)
{
    size_t span;

    if (m == NULL || !m->configured)
        return -1;
    span = (3 * m->tx.symbols_per_block + 1) *
        m->tx.max_output_len + (size_t)OLIVIA_RX_BLOCK;
    if (m->start_tones)
        span += (size_t)OLIVIA_TONE_DUR;
    return (int)span;
}
