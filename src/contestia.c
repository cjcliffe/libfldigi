/* Copyright (c) 2006-2010 Dave Freese, W1HKJ.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Contestia modem, ported from FLDigi 4.1.23:
 * src/contestia/contestia.cxx with the shared Jalocha core in
 * pj_core.c.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <fldigi/contestia.h>

#include "pj_core.h"

#define CONTESTIA_RATE 8000.0
#define CONTESTIA_TONE_DUR 8192
#define CONTESTIA_SR4 2048
#define CONTESTIA_RX_BLOCK 512
#define CONTESTIA_MPI 3.14159265358979323846
#define CONTESTIA_SIGLIMIT 0.95

struct fldi_contestia {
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
    double ampshape[CONTESTIA_SR4];
    double tonebuff[CONTESTIA_TONE_DUR];
    double preamblephase;
    double rx_scratch[CONTESTIA_RX_BLOCK];
    double *tx_scratch;
    pj_tx_t tx;
    pj_rx_t rx;
};

void fldi_contestia_default_config(fldi_contestia_config_t *cfg)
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

int fldi_contestia_native_rate(void)
{
    return 8000;
}

static int valid_config(const fldi_contestia_config_t *cfg)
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

static double contestia_squelch_threshold(const fldi_contestia_t *m)
{
    double t;

    if (m->squelch_open)
        return 3.0;
    t = m->squelch_value / 5.0 + 3.0;
    if (t < 3.0)
        t = 3.0;
    if (t > 90.0)
        t = 90.0;
    return t;
}

static void contestia_shape_ampshape(fldi_contestia_t *m)
{
    int i;

    for (i = 0; i < CONTESTIA_SR4; i++)
        m->ampshape[i] = 1.0;
    for (i = 0; i < CONTESTIA_SR4 / 8; i++)
        m->ampshape[i] = m->ampshape[CONTESTIA_SR4 - 1 - i] =
            0.5 * (1.0 - cos(CONTESTIA_MPI * (double)i /
                (double)(CONTESTIA_SR4 / 8)));
}

static int contestia_build(fldi_contestia_t *m,
    const fldi_contestia_config_t *cfg)
{
    double bw_half, tx_fcm, rx_fcm, rx_fcm_stale;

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
    bw_half = (double)(m->bandwidth / 2);
    if (m->reverse) {
        tx_fcm = (m->center_hz + bw_half) / 500.0;
        rx_fcm = (m->center_hz + bw_half) / 500.0;
        rx_fcm_stale = (1000.0 + bw_half) / 500.0;
    } else {
        tx_fcm = (m->center_hz - bw_half) / 500.0;
        rx_fcm = (m->center_hz - bw_half) / 500.0;
        rx_fcm_stale = (1000.0 - bw_half) / 500.0;
    }
    m->tx.contestia = 1;
    m->tx.tones = (size_t)m->tones;
    m->tx.bandwidth = (size_t)m->bandwidth;
    m->tx.sample_rate = CONTESTIA_RATE;
    m->tx.output_sample_rate = CONTESTIA_RATE;
    m->tx.fcm = (float)tx_fcm;
    m->tx.reverse = m->reverse;
    if (pj_tx_preset(&m->tx) < 0)
        return -1;
    m->rx.contestia = 1;
    m->rx.tones = (size_t)m->tones;
    m->rx.bandwidth = (size_t)m->bandwidth;
    m->rx.sync_margin = (size_t)m->smargin;
    m->rx.sync_integ_len = (size_t)m->sinteg;
    m->rx.sync_threshold = contestia_squelch_threshold(m);
    m->rx.sample_rate = CONTESTIA_RATE;
    m->rx.input_sample_rate = CONTESTIA_RATE;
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

fldi_contestia_t *fldi_contestia_alloc(
    const fldi_contestia_config_t *cfg)
{
    fldi_contestia_config_t actual;
    fldi_contestia_t *m;

    if (cfg == NULL) {
        fldi_contestia_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_contestia_t *)malloc(sizeof(*m));
    if (m == NULL)
        return NULL;
    memset(m, 0, sizeof(*m));
    contestia_shape_ampshape(m);
    pj_tx_init(&m->tx);
    pj_rx_init(&m->rx);
    if (contestia_build(m, cfg) != 0) {
        pj_tx_free(&m->tx);
        pj_rx_free(&m->rx);
        free(m->tx_scratch);
        free(m);
        return NULL;
    }
    return m;
}

void fldi_contestia_free(fldi_contestia_t *m)
{
    if (m == NULL)
        return;
    pj_tx_free(&m->tx);
    pj_rx_free(&m->rx);
    free(m->tx_scratch);
    free(m);
}

int fldi_contestia_apply_config(fldi_contestia_t *m,
    const fldi_contestia_config_t *cfg)
{
    if (m == NULL || !valid_config(cfg))
        return -1;
    m->configured = 0;
    if (contestia_build(m, cfg) != 0)
        return -1;
    return 0;
}

void fldi_contestia_reset_rx(fldi_contestia_t *m)
{
    if (m == NULL || !m->configured)
        return;
    pj_rx_reset(&m->rx);
    m->escape = 0;
}

static int contestia_unescape(fldi_contestia_t *m, int c)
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

int fldi_contestia_rx_feed(fldi_contestia_t *m,
    const float *samples, int n, char *out, int cap)
{
    int pos = 0, total = 0;

    if (m == NULL || !m->configured || n < 0 || cap < 0)
        return -1;
    if (n > 0 && samples == NULL)
        return -1;
    if (cap > 0 && out == NULL)
        return -1;
    m->rx.sync_threshold = contestia_squelch_threshold(m);
    while (pos < n) {
        int len = n - pos > CONTESTIA_RX_BLOCK ?
            CONTESTIA_RX_BLOCK : n - pos;
        int i;
        uint8_t ch;

        for (i = 0; i < len; i++)
            m->rx_scratch[i] = (double)samples[pos + i];
        if (pj_rx_process(&m->rx, m->rx_scratch,
            (size_t)len) < 0)
            return -1;
        while (pj_rx_getchar(&m->rx, &ch) > 0) {
            int c = contestia_unescape(m, ch);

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

int fldi_contestia_rx_max_chars(const fldi_contestia_t *m, int n)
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

int fldi_contestia_rx_flush(fldi_contestia_t *m, char *out, int cap)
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

int fldi_contestia_rx_flush_max_chars(const fldi_contestia_t *m)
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
} contestia_txout;

static int contestia_tx_prep(fldi_contestia_t *m, float *out,
    int cap, contestia_txout *t)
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

static void contestia_emit(fldi_contestia_t *m, contestia_txout *t,
    const double *s, int n)
{
    double mult = pow(10.0, m->txlevel_db / 20.0);
    int i;

    if (mult > CONTESTIA_SIGLIMIT)
        mult = CONTESTIA_SIGLIMIT;
    for (i = 0; i < n; i++) {
        double v = s[i] * mult;

        if (v > CONTESTIA_SIGLIMIT)
            v = CONTESTIA_SIGLIMIT;
        if (v < -CONTESTIA_SIGLIMIT)
            v = -CONTESTIA_SIGLIMIT;
        if (t->n < t->cap)
            t->p[t->n++] = (float)v;
        else
            t->trunc = 1;
    }
}

static void contestia_emit_block(fldi_contestia_t *m,
    contestia_txout *t)
{
    int n = pj_tx_output(&m->tx, m->tx_scratch);

    if (n > 0)
        contestia_emit(m, t, m->tx_scratch, n);
}

static double contestia_nco(fldi_contestia_t *m, double freq)
{
    m->preamblephase += 2.0 * CONTESTIA_MPI * freq /
        CONTESTIA_RATE;
    if (m->preamblephase > 2.0 * CONTESTIA_MPI)
        m->preamblephase -= 2.0 * CONTESTIA_MPI;
    return cos(m->preamblephase);
}

static void contestia_send_tones(fldi_contestia_t *m,
    contestia_txout *t)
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
    for (i = 0; i < CONTESTIA_SR4; i++)
        m->tonebuff[2 * CONTESTIA_SR4 + i] = m->tonebuff[i] =
            contestia_nco(m, freqa) * m->ampshape[i];
    m->preamblephase = 0.0;
    for (i = 0; i < CONTESTIA_SR4; i++)
        m->tonebuff[3 * CONTESTIA_SR4 + i] =
            m->tonebuff[CONTESTIA_SR4 + i] =
            contestia_nco(m, freqb) * m->ampshape[i];
    contestia_emit(m, t, m->tonebuff, CONTESTIA_TONE_DUR);
}

static void contestia_tx_restart(fldi_contestia_t *m)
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

int fldi_contestia_tx_begin(fldi_contestia_t *m, float *out,
    int cap)
{
    contestia_txout t;

    if (contestia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    contestia_tx_restart(m);
    pj_rand_init(&m->tx.modulator.rand);
    pj_tx_start(&m->tx);
    m->escape = 0;
    contestia_send_tones(m, &t);
    pj_tx_putchar(&m->tx, 0);
    m->tx_active = 1;
    return t.trunc ? -2 : t.n;
}

int fldi_contestia_tx_putc(fldi_contestia_t *m, int c,
    float *out, int cap)
{
    contestia_txout t;

    if (contestia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active || c < 0 || c > 255)
        return -1;
    while (pj_tx_ready(&m->tx) >= m->tx.bits_per_symbol)
        contestia_emit_block(m, &t);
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
    contestia_emit_block(m, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_contestia_tx_idle(fldi_contestia_t *m, float *out,
    int cap)
{
    contestia_txout t;

    if (contestia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active)
        return -1;
    if (pj_tx_ready(&m->tx) < m->tx.bits_per_symbol)
        pj_tx_putchar(&m->tx, 0);
    contestia_emit_block(m, &t);
    return t.trunc ? -2 : t.n;
}

int fldi_contestia_tx_end(fldi_contestia_t *m, float *out, int cap)
{
    contestia_txout t;

    if (contestia_tx_prep(m, out, cap, &t) != 0)
        return -1;
    if (!m->tx_active)
        return -1;
    pj_tx_stop(&m->tx);
    while (pj_tx_running(&m->tx))
        contestia_emit_block(m, &t);
    contestia_send_tones(m, &t);
    m->tx_active = 0;
    return t.trunc ? -2 : t.n;
}

int fldi_contestia_tx_begin_span(const fldi_contestia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return m->start_tones ? CONTESTIA_TONE_DUR : 0;
}

int fldi_contestia_tx_putc_span(const fldi_contestia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return (int)((m->tx.symbols_per_block + 1) *
        m->tx.max_output_len);
}

int fldi_contestia_tx_idle_span(const fldi_contestia_t *m)
{
    if (m == NULL || !m->configured)
        return -1;
    return (int)m->tx.max_output_len;
}

int fldi_contestia_tx_end_span(const fldi_contestia_t *m)
{
    size_t span;

    if (m == NULL || !m->configured)
        return -1;
    span = (3 * m->tx.symbols_per_block + 1) *
        m->tx.max_output_len;
    if (m->start_tones)
        span += (size_t)CONTESTIA_TONE_DUR;
    return (int)span;
}
