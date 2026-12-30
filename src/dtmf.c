/* Copyright (c) 2011 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * DTMF modem ported from FLDigi 4.1.23: src/dtmf/dtmf.cxx,
 * src/filters/filters.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include <fldigi/dtmf.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DTMF_NUMTONES 8
#define DTMF_FLUSH_TIME 10

static const int dtmf_row[4] = { 697, 770, 852, 941 };
static const int dtmf_col[4] = { 1209, 1336, 1477, 1633 };
static const char dtmf_rc[] = "123A456B789C*0#D";

typedef struct {
    double k1;
    double k2;
    double k3;
    double q0;
    double q1;
    double q2;
    int count;
    int n;
} dtmf_goertzel;

static void dtmf_goertzel_reset(dtmf_goertzel *g, int n,
    double freq, double sr)
{
    double w = 2 * M_PI * freq / sr;

    g->k1 = cos(w);
    g->k2 = sin(w);
    g->k3 = 2.0 * g->k1;
    g->q0 = 0.0;
    g->q1 = 0.0;
    g->q2 = 0.0;
    g->count = n;
    g->n = n;
}

static void dtmf_goertzel_run(dtmf_goertzel *g, double sample)
{
    g->q0 = sample + g->k3 * g->q1 - g->q2;
    g->q2 = g->q1;
    g->q1 = g->q0;
    if (g->count)
        g->count--;
}

static double dtmf_goertzel_mag(dtmf_goertzel *g)
{
    return g->q2 * g->q2 + g->q1 * g->q1 -
        g->k3 * g->q2 * g->q1;
}

struct fldi_dtmf {
    fldi_dtmf_config_t cfg;
    double txlevel;
    int framesize;
    int tonelen;
    int rt;
    double *shape;
    dtmf_goertzel filt[DTMF_NUMTONES];
    double power[DTMF_NUMTONES];
    double maxpower;
    double data[350];
    size_t dptr;
    int silence_time;
    int pending;
    int last;
};

void fldi_dtmf_default_config(fldi_dtmf_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->sample_rate = 8000;
    cfg->duration_ms = 50;
    cfg->txlevel_db = -3.0f;
    cfg->squelch_level = 5.0;
}

static int dtmf_valid(const fldi_dtmf_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->sample_rate < 4000 || cfg->sample_rate > 192000)
        return 0;
    if (cfg->duration_ms < 4)
        return 0;
    return 1;
}

static void dtmf_build(fldi_dtmf_t *m)
{
    double sr = (double)m->cfg.sample_rate;
    int i;

    m->framesize = m->cfg.sample_rate == 8000 ? 240 : 331;
    m->tonelen = (int)(m->cfg.duration_ms * sr / 1000.0);
    if (m->tonelen > 16384)
        m->tonelen = 16384;
    m->rt = (int)(sr * 4 / 1000.0);
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    if (m->txlevel > 0.95)
        m->txlevel = 0.95;
    for (i = 0; i < m->rt; i++)
        m->shape[i] = 0.5 *
            (1.0 - cos(M_PI * i / m->rt));
}

static void dtmf_rx_reset(fldi_dtmf_t *m)
{
    int i;

    for (i = 0; i < 4; i++)
        dtmf_goertzel_reset(&m->filt[i], 240,
            (double)dtmf_row[i], 8000.0);
    for (i = 0; i < 4; i++)
        dtmf_goertzel_reset(&m->filt[i + 4], 240,
            (double)dtmf_col[i], 8000.0);
    memset(m->data, 0, sizeof(m->data));
    m->dptr = 0;
    m->silence_time = 0;
    m->pending = 0;
    m->last = ' ';
    m->maxpower = 0.0;
}

fldi_dtmf_t *fldi_dtmf_alloc(const fldi_dtmf_config_t *cfg)
{
    fldi_dtmf_config_t use;
    fldi_dtmf_t *m;

    if (cfg == NULL) {
        fldi_dtmf_default_config(&use);
        cfg = &use;
    }
    if (!dtmf_valid(cfg))
        return NULL;
    m = (fldi_dtmf_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    m->rt = (int)((double)m->cfg.sample_rate * 4 / 1000.0);
    m->shape = (double *)malloc(
        ((size_t)m->rt + 1) * sizeof(*m->shape));
    if (m->shape == NULL) {
        free(m);
        return NULL;
    }
    dtmf_build(m);
    dtmf_rx_reset(m);
    return m;
}

void fldi_dtmf_free(fldi_dtmf_t *m)
{
    if (m == NULL)
        return;
    free(m->shape);
    free(m);
}

int fldi_dtmf_apply_config(fldi_dtmf_t *m,
    const fldi_dtmf_config_t *cfg)
{
    int rt;

    if (m == NULL || !dtmf_valid(cfg))
        return -1;
    rt = (int)((double)cfg->sample_rate * 4 / 1000.0);
    if (rt != m->rt) {
        double *shape = (double *)malloc(
            ((size_t)rt + 1) * sizeof(*shape));

        if (shape == NULL)
            return -1;
        free(m->shape);
        m->shape = shape;
        m->rt = rt;
    }
    m->cfg = *cfg;
    dtmf_build(m);
    dtmf_rx_reset(m);
    return 0;
}

void fldi_dtmf_reset_rx(fldi_dtmf_t *m)
{
    if (m == NULL)
        return;
    dtmf_rx_reset(m);
}

static int dtmf_decode(fldi_dtmf_t *m)
{
    double sr = (double)m->cfg.sample_rate;
    double minpower;
    int i, r = -1, c = -1;
    double pwr = 0;

    for (i = 0; i < 4; i++)
        dtmf_goertzel_reset(&m->filt[i], 240,
            (double)dtmf_row[i], sr);
    for (i = 0; i < 4; i++)
        dtmf_goertzel_reset(&m->filt[i + 4], 240,
            (double)dtmf_col[i], sr);
    for (i = 0; i < m->framesize; i++) {
        int j;

        for (j = 0; j < DTMF_NUMTONES; j++)
            dtmf_goertzel_run(&m->filt[j], m->data[i]);
    }
    for (i = 0; i < DTMF_NUMTONES; i++)
        m->power[i] = dtmf_goertzel_mag(&m->filt[i]);
    m->maxpower = 0;
    minpower = 1e6;
    for (i = 0; i < DTMF_NUMTONES; i++) {
        if (m->power[i] > m->maxpower)
            m->maxpower = m->power[i];
        if (m->power[i] < minpower)
            minpower = m->power[i];
    }
    if (minpower == 0)
        minpower = 1e-3;
    if (m->maxpower < 10 * m->cfg.squelch_level)
        return ' ';
    for (i = 0; i < 4; i++) {
        if (m->power[i] > pwr) {
            pwr = m->power[i];
            r = i;
        }
    }
    pwr = 0;
    for (i = 0; i < 4; i++) {
        if (m->power[i + 4] > pwr) {
            pwr = m->power[i + 4];
            c = i;
        }
    }
    if (r == -1 || c == -1)
        return ' ';
    return dtmf_rc[r * 4 + c];
}

int fldi_dtmf_rx_feed(fldi_dtmf_t *m, const float *samples,
    int n, char *out, int cap)
{
    int produced = 0;
    int bufptr = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    while (1) {
        int i, x;

        for (i = (int)m->dptr; i < m->framesize; i++) {
            m->data[i] = samples[bufptr];
            bufptr++;
            if (bufptr == n)
                break;
        }
        if (i < m->framesize) {
            m->dptr = (size_t)(i + 1);
            break;
        }
        m->dptr = 0;
        x = dtmf_decode(m);
        if (x == ' ') {
            m->silence_time++;
            if (m->silence_time == 4 && m->pending) {
                if (produced < cap)
                    out[produced] = ' ';
                produced++;
            }
            if (m->silence_time == DTMF_FLUSH_TIME) {
                m->silence_time = 0;
                m->pending = 0;
            }
        } else {
            m->silence_time = 0;
            if (x != m->last && m->last == ' ') {
                if (produced < cap)
                    out[produced] = (char)x;
                produced++;
                m->pending = 1;
            }
        }
        m->last = x;
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_dtmf_rx_max_chars(const fldi_dtmf_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / 240 + 2;
}

static int dtmf_silence(fldi_dtmf_t *m, float *out, int cap)
{
    int i;

    if (cap < m->tonelen)
        return -2;
    for (i = 0; i < m->tonelen; i++)
        out[i] = 0.0f;
    return m->tonelen;
}

static int dtmf_two_tones(fldi_dtmf_t *m, int ch, float *out,
    int cap)
{
    const char *at = strchr(dtmf_rc, ch);
    int pos, r, c, i;
    double sr, incr_r, incr_c, phase_r, phase_c;

    if (at == NULL)
        return 0;
    if (cap < m->tonelen)
        return -2;
    pos = (int)(at - dtmf_rc);
    r = pos / 4;
    c = pos % 4;
    sr = (double)m->cfg.sample_rate;
    incr_r = 2.0 * M_PI * dtmf_row[r] / sr;
    incr_c = 2.0 * M_PI * dtmf_col[c] / sr;
    phase_r = 0;
    phase_c = 0;
    for (i = 0; i < m->tonelen; i++) {
        double v = 0.5 * sin(phase_r);

        v += 0.5 * sin(phase_c);
        phase_r += incr_r;
        phase_c += incr_c;
        if (i < m->rt)
            v *= m->shape[i];
        if (i >= m->tonelen - m->rt)
            v *= m->shape[m->tonelen - 1 - i];
        v *= m->txlevel;
        if (v > 0.95)
            v = 0.95;
        else if (v < -0.95)
            v = -0.95;
        out[i] = (float)v;
    }
    return m->tonelen;
}

int fldi_dtmf_tx_begin(fldi_dtmf_t *m, float *out, int cap)
{
    if (m == NULL)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return 0;
}

int fldi_dtmf_tx_putc(fldi_dtmf_t *m, int c, float *out,
    int cap)
{
    int total = 0, n;

    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (c == ' ' || c == ',' || c == '-') {
        n = dtmf_silence(m, out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
    } else if ((c >= '0' && c <= '9') || c == '*' ||
        c == '#' || (c >= 'A' && c <= 'D')) {
        n = dtmf_two_tones(m, c, out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
    }
    n = dtmf_silence(m, out + total, cap - total);
    if (n < 0)
        return n;
    return total + n;
}

int fldi_dtmf_tx_end(fldi_dtmf_t *m, float *out, int cap)
{
    if (m == NULL)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return 0;
}

int fldi_dtmf_tx_char_span(const fldi_dtmf_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->tonelen;
}
