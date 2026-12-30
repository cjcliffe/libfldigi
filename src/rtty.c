/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/cw_rtty/rtty.cxx, FLDigi 4.1.23. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <fldigi/rtty.h>
#include <fldigi/fftfilt.h>

#define FLDI_RTTY_TWOPI 6.283185307179586f
#define FLDI_RTTY_PI 3.141592653589793f
#define FLDI_RTTY_MAXPIPE 1024
#define FLDI_RTTY_LETTERS 0x100
#define FLDI_RTTY_FIGURES 0x200
#define FLDI_RTTY_SIGLIMIT 0.95f

enum {
    RX_IDLE = 0,
    RX_START,
    RX_DATA,
    RX_STOP
};

static const char letters[32] = {
    '\0', 'E', '\n', 'A', ' ', 'S', 'I', 'U',
    '\r', 'D', 'R', 'J', 'N', 'F', 'C', 'K',
    'T', 'Z', 'L', 'W', 'H', 'Y', 'P', 'Q',
    'O', 'B', 'G', ' ', 'M', 'X', 'V', ' '
};

static const char figures[32] = {
    '\0', '3', '\n', '-', ' ', '\a', '8', '7',
    '\r', '$', '4', '\'', ',', '!', ':', '(',
    '5', '"', ')', '2', '#', '6', '0', '1',
    '9', '?', '&', ' ', '.', '/', ';', ' '
};

typedef struct {
    float *table;
    int size;
    int state;
    float acc;
    long c0, c1, c2, c3, c4, c5;
    float f0, f1, f2, f3, f4, f5;
} shaper_t;

struct fldi_rtty {
    float samplerate;
    float center;
    float baud;
    float shift;
    int nbits;
    int parity;
    float stop_bits;
    int reverse;
    int cwi;
    int afc_enabled;
    int afc_speed;
    float afc_lo;
    float afc_hi;
    int squelch_open;
    int rx_lowercase;
    int shaped_tx;
    float txlevel_db;
    int preamble_ltrs;
    int autocrlf;
    int autocrlf_count;
    int crcrlf;
    int uos_tx;
    int uos_rx;

    int symbollen;
    int stoplen;
    int filter_len;

    fldi_fftfilt_t *mark_filt;
    fldi_fftfilt_t *space_filt;
    int *bit_buf;
    int bit_cap;
    float *tx_scratch;
    int tx_scratch_cap;

    int rxstate;
    int rxmode;
    int counter;
    int bitcntr;
    int rxdata;
    double mark_phase;
    double space_phase;
    float mark_mag;
    float space_mag;
    float mark_env;
    float space_env;
    float mark_noise;
    float space_noise;
    float noise_floor;
    int bit;
    fldi_complex_f mark_hist[FLDI_RTTY_MAXPIPE];
    fldi_complex_f space_hist[FLDI_RTTY_MAXPIPE];
    int inp_ptr;
    float freqerr;
    int lastchar;

    int shift_state;
    /* Phase accumulators stay double: a fixed float increment error
     * would drift linearly with transmission time. */
    double phaseacc;
    int preamble;
    int line_count;
    double osc1_phase;
    double osc2_phase;
    shaper_t shaper1;
    shaper_t shaper2;
    float maxamp;
    int sig_start;
    int sig_stop;
};

void fldi_rtty_default_config(fldi_rtty_config_t *cfg)
{
    cfg->samplerate = 8000.0f;
    cfg->center_hz = 1500.0f;
    cfg->baud = 45.0f;
    cfg->shift_hz = 170.0f;
    cfg->bits = 5;
    cfg->parity = FLDI_RTTY_PARITY_NONE;
    cfg->stop_bits = 1.5f;
    cfg->reverse = 0;
    cfg->filter_len = 0;
    cfg->cwi = 0;
    cfg->afc_enabled = 1;
    cfg->afc_speed = 1;
    cfg->afc_lo_hz = 0.0f;
    cfg->afc_hi_hz = 3000.0f;
    cfg->squelch_open = 1;
    cfg->rx_lowercase = 0;
    cfg->shaped_tx = 1;
    cfg->txlevel_db = -3.0f;
    cfg->preamble_ltrs = 2;
    cfg->autocrlf = 1;
    cfg->autocrlf_count = 72;
    cfg->crcrlf = 0;
    cfg->uos_tx = 1;
    cfg->uos_rx = 1;
}

static int valid_config(const fldi_rtty_config_t *cfg)
{
    if (cfg->samplerate <= 0.0f || cfg->center_hz <= 0.0f)
        return 0;
    if (cfg->baud < 20.0f || cfg->baud * 2.0f > cfg->samplerate)
        return 0;
    if (cfg->shift_hz <= 0.0f)
        return 0;
    if (cfg->bits != 5 && cfg->bits != 7 && cfg->bits != 8)
        return 0;
    if (cfg->parity < FLDI_RTTY_PARITY_NONE ||
        cfg->parity > FLDI_RTTY_PARITY_ONE)
        return 0;
    if (cfg->stop_bits != 1.0f && cfg->stop_bits != 1.5f &&
        cfg->stop_bits != 2.0f)
        return 0;
    if (cfg->filter_len != 0 &&
        (cfg->filter_len < 4 || (cfg->filter_len & 1) != 0))
        return 0;
    if (cfg->cwi < 0 || cfg->cwi > 2)
        return 0;
    if (cfg->afc_speed < 0 || cfg->afc_speed > 2)
        return 0;
    if (cfg->afc_lo_hz >= cfg->afc_hi_hz)
        return 0;
    if (cfg->preamble_ltrs < 0 || cfg->autocrlf_count <= 0)
        return 0;
    return 1;
}

static int default_filter_len(float baud)
{
    if (baud <= 110.0f)
        return 512;
    if (baud <= 150.0f)
        return 256;
    if (baud <= 200.0f)
        return 128;
    return 64;
}

static float decayavg(float average, float input, int weight)
{
    if (weight <= 1)
        return input;
    return ((input - average) / (float)weight) + average;
}

static float clampf(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static fldi_complex_f mixer(double *phase, float freq, float rate,
    fldi_complex_f in)
{
    fldi_complex_f z;
    float c = (float)cos(*phase);
    float s = (float)sin(*phase);

    z.re = c * in.re - s * in.im;
    z.im = s * in.re + c * in.im;
    *phase -= (double)FLDI_RTTY_TWOPI * (double)freq / (double)rate;
    if (*phase < -(double)FLDI_RTTY_TWOPI)
        *phase += (double)FLDI_RTTY_TWOPI;
    return z;
}

static int rparity(unsigned int c)
{
    int p = 0;

    while (c) {
        p += (int)(c & 1u);
        c >>= 1;
    }
    return p & 1;
}

static int tx_parity(const fldi_rtty_t *m, unsigned int c)
{
    c &= (unsigned int)((1 << m->nbits) - 1);
    switch (m->parity) {
    default:
    case FLDI_RTTY_PARITY_NONE:
    case FLDI_RTTY_PARITY_ZERO:
        return 0;
    case FLDI_RTTY_PARITY_ODD:
        return rparity(c);
    case FLDI_RTTY_PARITY_EVEN:
        return !rparity(c);
    case FLDI_RTTY_PARITY_ONE:
        return 1;
    }
}

static int baudot_enc(int data)
{
    int i, c, mode;

    mode = 0;
    c = -1;
    if (islower(data))
        data = toupper(data);
    for (i = 0; i < 32; i++) {
        if (data == letters[i]) {
            mode |= FLDI_RTTY_LETTERS;
            c = i;
        }
        if (data == figures[i]) {
            mode |= FLDI_RTTY_FIGURES;
            c = i;
        }
        if (c != -1)
            return mode | c;
    }
    return -1;
}

static int baudot_dec(fldi_rtty_t *m, unsigned int data)
{
    int out = 0;

    switch (data) {
    case 0x1F:
        m->rxmode = FLDI_RTTY_LETTERS;
        break;
    case 0x1B:
        m->rxmode = FLDI_RTTY_FIGURES;
        break;
    case 0x04:
        if (m->uos_rx)
            m->rxmode = FLDI_RTTY_LETTERS;
        return ' ';
    default:
        if (m->rxmode == FLDI_RTTY_LETTERS)
            out = letters[data];
        else
            out = figures[data];
        break;
    }
    return out;
}

static int decode_char(fldi_rtty_t *m)
{
    unsigned int parbit, par, data;

    parbit = ((unsigned int)m->rxdata >> m->nbits) & 1u;
    par = (unsigned int)tx_parity(m, (unsigned int)m->rxdata);
    if (m->parity != FLDI_RTTY_PARITY_NONE && parbit != par)
        return 0;
    data = (unsigned int)m->rxdata & (unsigned int)((1 << m->nbits) - 1);
    if (m->nbits == 5)
        return baudot_dec(m, data);
    return (int)data;
}

static double rcos(double t, double period, double alpha)
{
    double tat;
    const double pi = 3.141592653589793;

    if (t == 0.0)
        return 1.0;
    tat = period / (2.0 * alpha);
    if (fabs(t) == tat)
        return (alpha / 2.0) * sin(pi / (2.0 * alpha));
    return (sin(pi * t / period) / (pi * t / period)) *
        cos(alpha * pi * t / period) / (1.0 - (t / tat) * (t / tat));
}

static void shaper_reset(shaper_t *s)
{
    s->state = 0;
    s->acc = 0.0f;
    s->c0 = 1024;
    s->c1 = 1024;
    s->c2 = 1024;
    s->c3 = 1024;
    s->c4 = 1024;
    s->c5 = 1024;
    s->f0 = 0.0f;
    s->f1 = 0.0f;
    s->f2 = 0.0f;
    s->f3 = 0.0f;
    s->f4 = 0.0f;
    s->f5 = 0.0f;
}

static int shaper_preset(shaper_t *s, float baud, float rate)
{
    int x, size;
    /* The table build matches upstream double arithmetic exactly;
     * the size truncates off an exact integer for standard rates,
     * so float math would lose an entry. */
    double dbaud = (double)baud;
    double drate = (double)rate;
    double sum;

    size = (int)(drate / dbaud * 5.49);
    free(s->table);
    s->table = (float *)malloc((size_t)size * sizeof(*s->table));
    if (s->table == NULL) {
        s->size = 0;
        return -1;
    }
    s->size = size;
    sum = 0.0;
    for (x = 0; x < size; x++) {
        int offset = size / 2;
        double period = (1.0 / 1.568) * drate / (dbaud * 2.0);
        double t = (double)(x - offset);

        s->table[x] = (float)rcos(t, period, 1.0);
        sum += (double)s->table[x];
    }
    for (x = 0; x < size; x++)
        s->table[x] *= (float)(1.0 / sum);
    shaper_reset(s);
    return 0;
}

static float shaper_update(shaper_t *s, int state)
{
    if (s->state != state) {
        float f;

        s->state = state;
        f = state ? 1.0f : -1.0f;
        if (s->c0 >= s->size) {
            s->c0 = 0;
            s->f0 = f;
        } else if (s->c1 >= s->size) {
            s->c1 = 0;
            s->f1 = f;
        } else if (s->c2 >= s->size) {
            s->c2 = 0;
            s->f2 = f;
        } else if (s->c3 >= s->size) {
            s->c3 = 0;
            s->f3 = f;
        } else if (s->c4 >= s->size) {
            s->c4 = 0;
            s->f4 = f;
        } else if (s->c5 >= s->size) {
            s->c5 = 0;
            s->f5 = f;
        }
    }
    if (s->c0 < s->size)
        s->acc += s->f0 * s->table[s->c0++];
    if (s->c1 < s->size)
        s->acc += s->f1 * s->table[s->c1++];
    if (s->c2 < s->size)
        s->acc += s->f2 * s->table[s->c2++];
    if (s->c3 < s->size)
        s->acc += s->f3 * s->table[s->c3++];
    if (s->c4 < s->size)
        s->acc += s->f4 * s->table[s->c4++];
    if (s->c5 < s->size)
        s->acc += s->f5 * s->table[s->c5++];
    return s->acc / 1.4142135623730951f;
}

static float osc_update(double *phase, float freq, float rate)
{
    *phase += (double)freq / (double)rate * (double)FLDI_RTTY_TWOPI;
    if (*phase > (double)FLDI_RTTY_TWOPI)
        *phase -= (double)FLDI_RTTY_TWOPI;
    return (float)sin(*phase);
}

static int is_mark_space(fldi_rtty_t *m, int *correction)
{
    int i;

    *correction = 0;
    if (m->bit_buf[0] && !m->bit_buf[m->symbollen - 1]) {
        for (i = 0; i < m->symbollen; i++)
            *correction += m->bit_buf[i];
        if (abs(m->symbollen / 2 - *correction) < 6)
            return 1;
    }
    return 0;
}

static int is_mark(fldi_rtty_t *m)
{
    return m->bit_buf[m->symbollen / 2];
}

/* Advance the bit-framing machine one filtered sample. Returns 1 on a
 * framed character or idle edge (the AFC event), with *out set to the
 * decoded char or -1 when nothing is emitted. */
static int rx_one(fldi_rtty_t *m, int bit, int *out)
{
    int i, flag = 0;

    *out = -1;
    for (i = 1; i < m->symbollen; i++)
        m->bit_buf[i - 1] = m->bit_buf[i];
    m->bit_buf[m->symbollen - 1] = bit;
    switch (m->rxstate) {
    case RX_IDLE: {
        int correction;

        if (is_mark_space(m, &correction)) {
            m->rxstate = RX_START;
            m->counter = correction;
        }
        break;
    }
    case RX_START:
        if (--m->counter == 0) {
            if (!is_mark(m)) {
                m->rxstate = RX_DATA;
                m->counter = m->symbollen;
                m->bitcntr = 0;
                m->rxdata = 0;
            } else {
                m->rxstate = RX_IDLE;
            }
        }
        break;
    case RX_DATA:
        if (--m->counter == 0) {
            m->rxdata |= is_mark(m) << m->bitcntr++;
            m->counter = m->symbollen;
        }
        if (m->bitcntr ==
            m->nbits + (m->parity != FLDI_RTTY_PARITY_NONE ? 1 : 0))
            m->rxstate = RX_STOP;
        break;
    case RX_STOP:
        if (--m->counter == 0) {
            if (is_mark(m) && m->squelch_open) {
                int c = decode_char(m);

                if (c != 0) {
                    if (c == '\r' && m->lastchar == '\r')
                        ;
                    else if (c == '\n' && m->lastchar == '\n')
                        ;
                    else
                        *out = m->rx_lowercase ? tolower(c) : c;
                    m->lastchar = c;
                }
                flag = 1;
            }
            m->rxstate = RX_IDLE;
        }
        break;
    default:
        break;
    }
    return flag;
}

static void afc_track(fldi_rtty_t *m)
{
    int mp0, mp1;
    fldi_complex_f a, b;
    float re, im, ferr;
    int weight;

    mp0 = m->inp_ptr - 2;
    mp1 = mp0 + 1;
    if (mp0 < 0)
        mp0 += FLDI_RTTY_MAXPIPE;
    if (mp1 < 0)
        mp1 += FLDI_RTTY_MAXPIPE;
    if (!m->reverse) {
        a = m->mark_hist[mp1];
        b = m->mark_hist[mp0];
    } else {
        a = m->space_hist[mp1];
        b = m->space_hist[mp0];
    }
    re = a.re * b.re + a.im * b.im;
    im = a.re * b.im - a.im * b.re;
    ferr = (FLDI_RTTY_TWOPI * m->samplerate / m->baud) * atan2f(im, re);
    if (fabsf(ferr) > m->baud / 2.0f)
        ferr = 0.0f;
    weight = m->afc_speed == 0 ? 8 : m->afc_speed == 1 ? 4 : 1;
    m->freqerr = decayavg(m->freqerr, ferr / 8.0f, weight);
    if (m->afc_enabled && m->squelch_open)
        fldi_rtty_set_center(m, m->center - m->freqerr);
}

int fldi_rtty_rx_feed(fldi_rtty_t *m, const float *samples, int n,
    char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        fldi_complex_f z, zmark, zspace;
        const fldi_complex_f *zp_mark, *zp_space;
        int n_out, k;

        z.re = samples[i];
        z.im = samples[i];
        zmark = mixer(&m->mark_phase, m->center + m->shift / 2.0f,
            m->samplerate, z);
        fldi_fftfilt_run(m->mark_filt, zmark, &zp_mark);
        zspace = mixer(&m->space_phase, m->center - m->shift / 2.0f,
            m->samplerate, z);
        n_out = fldi_fftfilt_run(m->space_filt, zspace, &zp_space);
        for (k = 0; k < n_out; k++) {
            float mclipped, sclipped, v3;
            int bit, event, emitted;

            m->mark_mag = fldi_cabs(zp_mark[k]);
            m->mark_env = decayavg(m->mark_env, m->mark_mag,
                m->mark_mag > m->mark_env ?
                m->symbollen / 4 : m->symbollen * 16);
            m->mark_noise = decayavg(m->mark_noise, m->mark_mag,
                m->mark_mag < m->mark_noise ?
                m->symbollen / 4 : m->symbollen * 48);
            m->space_mag = fldi_cabs(zp_space[k]);
            m->space_env = decayavg(m->space_env, m->space_mag,
                m->space_mag > m->space_env ?
                m->symbollen / 4 : m->symbollen * 16);
            m->space_noise = decayavg(m->space_noise, m->space_mag,
                m->space_mag < m->space_noise ?
                m->symbollen / 4 : m->symbollen * 48);
            m->noise_floor = m->space_noise < m->mark_noise ?
                m->space_noise : m->mark_noise;
            mclipped = m->mark_mag > m->mark_env ? m->mark_env : m->mark_mag;
            sclipped =
                m->space_mag > m->space_env ? m->space_env : m->space_mag;
            if (mclipped < m->noise_floor)
                mclipped = m->noise_floor;
            if (sclipped < m->noise_floor)
                sclipped = m->noise_floor;
            switch (m->cwi) {
            case 1:
                m->space_env = sclipped = m->noise_floor;
                break;
            case 2:
                m->mark_env = mclipped = m->noise_floor;
                break;
            default:
                break;
            }
            v3 = (mclipped - m->noise_floor) * (m->mark_env - m->noise_floor) -
                (sclipped - m->noise_floor) * (m->space_env - m->noise_floor) -
                0.25f * ((m->mark_env - m->noise_floor) *
                    (m->mark_env - m->noise_floor) -
                    (m->space_env - m->noise_floor) *
                    (m->space_env - m->noise_floor));
            bit = v3 > 0.0f;
            m->bit = bit;
            m->mark_hist[m->inp_ptr] = zp_mark[k];
            m->space_hist[m->inp_ptr] = zp_space[k];
            m->inp_ptr = (m->inp_ptr + 1) % FLDI_RTTY_MAXPIPE;
            event = rx_one(m, m->reverse ? !bit : bit, &emitted);
            if (emitted >= 0) {
                if (produced < cap)
                    out[produced] = (char)emitted;
                produced++;
            }
            if (event)
                afc_track(m);
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_rtty_rx_max_chars(const fldi_rtty_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / ((m->nbits + 1) * m->symbollen) + 2;
}

static float tx_nco(fldi_rtty_t *m, float freq)
{
    m->phaseacc += (double)FLDI_RTTY_TWOPI * (double)freq /
        (double)m->samplerate;
    if (m->phaseacc > (double)FLDI_RTTY_TWOPI)
        m->phaseacc -= (double)FLDI_RTTY_TWOPI;
    return (float)cos(m->phaseacc);
}

/* Mirror one upstream ModulateXmtr mono call: consume pending edge
 * ramps, then apply the transmit level and clamp. */
static void emit_block(fldi_rtty_t *m, float *block, int len)
{
    int i;

    if (m->sig_start) {
        int num = len / 2;

        for (i = 0; i < num; i++)
            block[i] *= 0.5f * (1.0f - cosf(FLDI_RTTY_PI * (float)i /
                (float)num));
        m->sig_start = 0;
    }
    if (m->sig_stop) {
        int num = len / 2;

        for (i = 0; i < num; i++)
            block[len - i - 1] *= 0.5f * (1.0f - cosf(FLDI_RTTY_PI *
                (float)i / (float)num));
        m->sig_stop = 0;
    }
    {
        float mult = powf(10.0f, m->txlevel_db / 20.0f);

        if (mult > FLDI_RTTY_SIGLIMIT)
            mult = FLDI_RTTY_SIGLIMIT;
        for (i = 0; i < len; i++) {
            block[i] *= mult;
            if (block[i] < -FLDI_RTTY_SIGLIMIT)
                block[i] = -FLDI_RTTY_SIGLIMIT;
            if (block[i] > FLDI_RTTY_SIGLIMIT)
                block[i] = FLDI_RTTY_SIGLIMIT;
        }
    }
}

static void calibrate_shaper(fldi_rtty_t *m, int len)
{
    int j, i, sym = 0;

    for (j = 0; j < 100; j++) {
        float freq1 = m->center + m->shift / 2.0f;
        float freq2 = m->center - m->shift / 2.0f;

        sym = sym ? 0 : 1;
        for (i = 0; i < 3 * len; i++) {
            float mark = shaper_update(&m->shaper1, sym) *
                osc_update(&m->osc1_phase, freq1, m->samplerate);
            float space = shaper_update(&m->shaper2, !sym) *
                osc_update(&m->osc2_phase, freq2, m->samplerate);
            float signal = mark + space;

            if (m->maxamp < fabsf(signal))
                m->maxamp = fabsf(signal);
        }
    }
}

static void send_symbol(fldi_rtty_t *m, int symbol, int len, float *out)
{
    int i;

    if (m->reverse)
        symbol = !symbol;
    if (!m->shaped_tx) {
        float freq = symbol ? m->center + m->shift / 2.0f :
            m->center - m->shift / 2.0f;

        for (i = 0; i < len; i++)
            out[i] = tx_nco(m, freq);
    } else {
        float freq1 = m->center + m->shift / 2.0f;
        float freq2 = m->center - m->shift / 2.0f;

        if (m->maxamp == 0.0f)
            calibrate_shaper(m, len);
        for (i = 0; i < len; i++) {
            float mark = shaper_update(&m->shaper1, symbol) *
                osc_update(&m->osc1_phase, freq1, m->samplerate);
            float space = shaper_update(&m->shaper2, !symbol) *
                osc_update(&m->osc2_phase, freq2, m->samplerate);
            float signal = mark + space;

            if (m->maxamp < fabsf(signal))
                m->maxamp = fabsf(signal);
            out[i] = m->maxamp ? signal / m->maxamp : 0.0f;
        }
    }
    emit_block(m, out, len);
}

static void send_stop(fldi_rtty_t *m, float *out)
{
    int i;

    if (!m->shaped_tx) {
        float freq = m->reverse ? m->center - m->shift / 2.0f :
            m->center + m->shift / 2.0f;

        for (i = 0; i < m->stoplen; i++)
            out[i] = tx_nco(m, freq);
    } else {
        float freq1 = m->center + m->shift / 2.0f;
        float freq2 = m->center - m->shift / 2.0f;
        int symbol = m->reverse ? 0 : 1;

        for (i = 0; i < m->stoplen; i++) {
            float mark = shaper_update(&m->shaper1, symbol) *
                osc_update(&m->osc1_phase, freq1, m->samplerate);
            float space = shaper_update(&m->shaper2, !symbol) *
                osc_update(&m->osc2_phase, freq2, m->samplerate);
            float signal = mark + space;

            if (m->maxamp < fabsf(signal))
                m->maxamp = fabsf(signal);
            out[i] = m->maxamp ? signal / m->maxamp : 0.0f;
        }
    }
    emit_block(m, out, m->stoplen);
}

static int send_char(fldi_rtty_t *m, int c, float *out)
{
    int i, n = 0;

    if (m->nbits == 5) {
        if (c == FLDI_RTTY_LETTERS)
            c = 0x1F;
        if (c == FLDI_RTTY_FIGURES)
            c = 0x1B;
    }
    send_symbol(m, 0, m->symbollen, out + n);
    n += m->symbollen;
    for (i = 0; i < m->nbits; i++) {
        send_symbol(m, (c >> i) & 1, m->symbollen, out + n);
        n += m->symbollen;
    }
    if (m->parity != FLDI_RTTY_PARITY_NONE) {
        send_symbol(m, tx_parity(m, (unsigned int)c), m->symbollen, out + n);
        n += m->symbollen;
    }
    send_stop(m, out + n);
    n += m->stoplen;
    return n;
}

static int send_idle(fldi_rtty_t *m, float *out)
{
    if (m->nbits == 5) {
        int n = send_char(m, FLDI_RTTY_LETTERS, out);

        m->shift_state = FLDI_RTTY_LETTERS;
        return n;
    }
    return send_char(m, 0, out);
}

static int send_preamble(fldi_rtty_t *m, float *out)
{
    int i, n = 0;

    if (!m->preamble)
        return 0;
    m->sig_start = 1;
    for (i = 0; i < m->preamble_ltrs; i++)
        n += send_char(m, FLDI_RTTY_LETTERS, out + n);
    m->preamble = 0;
    return n;
}

static int tx_finish(fldi_rtty_t *m, int produced, float *out, int cap)
{
    int n, keep;

    if (produced > m->tx_scratch_cap)
        return -1;
    keep = produced < cap ? produced : cap;
    for (n = 0; n < keep; n++)
        out[n] = m->tx_scratch[n];
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_rtty_tx_putc(fldi_rtty_t *m, int c, float *out, int cap)
{
    int n;

    if (m == NULL || c < 0 || c > 255 || cap < 0 ||
        (cap > 0 && out == NULL))
        return -1;
    n = send_preamble(m, m->tx_scratch);
    if (m->nbits != 5) {
        n += send_char(m, c, m->tx_scratch + n);
        return tx_finish(m, n, out, cap);
    }
    if (isalpha(c) || isdigit(c) || isblank(c) || ispunct(c))
        ++m->line_count;
    if (m->autocrlf && c != '\n' && c != '\r' &&
        (m->line_count == m->autocrlf_count ||
        (m->line_count > m->autocrlf_count - 5 && c == ' '))) {
        m->line_count = 0;
        if (m->crcrlf)
            n += send_char(m, 0x08, m->tx_scratch + n);
        n += send_char(m, 0x08, m->tx_scratch + n);
        n += send_char(m, 0x02, m->tx_scratch + n);
        if (c == ' ')
            return tx_finish(m, n, out, cap);
    }
    if (c == '\r') {
        m->line_count = 0;
        n += send_char(m, 0x08, m->tx_scratch + n);
        return tx_finish(m, n, out, cap);
    }
    if (c == '\n') {
        m->line_count = 0;
        if (m->crcrlf)
            n += send_char(m, 0x08, m->tx_scratch + n);
        n += send_char(m, 0x02, m->tx_scratch + n);
        return tx_finish(m, n, out, cap);
    }
    if (c == ' ') {
        if (m->uos_tx) {
            n += send_char(m, FLDI_RTTY_LETTERS, m->tx_scratch + n);
            n += send_char(m, 0x04, m->tx_scratch + n);
            m->shift_state = FLDI_RTTY_LETTERS;
        } else {
            n += send_char(m, 0x04, m->tx_scratch + n);
        }
        return tx_finish(m, n, out, cap);
    }
    c = baudot_enc(c);
    if (c < 0)
        return tx_finish(m, n, out, cap);
    if ((c & 0x300) != m->shift_state) {
        if (m->shift_state == FLDI_RTTY_FIGURES) {
            n += send_char(m, FLDI_RTTY_LETTERS, m->tx_scratch + n);
            m->shift_state = FLDI_RTTY_LETTERS;
        } else {
            n += send_char(m, FLDI_RTTY_FIGURES, m->tx_scratch + n);
            m->shift_state = FLDI_RTTY_FIGURES;
        }
    }
    n += send_char(m, c & 0x1F, m->tx_scratch + n);
    return tx_finish(m, n, out, cap);
}

int fldi_rtty_tx_idle(fldi_rtty_t *m, float *out, int cap)
{
    int n;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    n = send_preamble(m, m->tx_scratch);
    n += send_idle(m, m->tx_scratch + n);
    return tx_finish(m, n, out, cap);
}

int fldi_rtty_tx_end(fldi_rtty_t *m, float *out, int cap)
{
    int i, n;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    n = send_preamble(m, m->tx_scratch);
    m->line_count = 0;
    if (m->nbits != 5) {
        if (m->crcrlf)
            n += send_char(m, '\r', m->tx_scratch + n);
        n += send_char(m, '\r', m->tx_scratch + n);
        n += send_char(m, '\n', m->tx_scratch + n);
    } else {
        if (m->crcrlf)
            n += send_char(m, 0x08, m->tx_scratch + n);
        n += send_char(m, 0x08, m->tx_scratch + n);
        n += send_char(m, 0x02, m->tx_scratch + n);
    }
    {
        float freq1 = m->center + m->shift / 2.0f;
        float freq2 = m->center - m->shift / 2.0f;
        float *dst = m->tx_scratch + n;

        for (i = 0; i < m->symbollen * 6; i++) {
            float mark = shaper_update(&m->shaper1, 0) *
                osc_update(&m->osc1_phase, freq1, m->samplerate);
            float space = shaper_update(&m->shaper2, 0) *
                osc_update(&m->osc2_phase, freq2, m->samplerate);
            float signal = mark + space;

            if (m->maxamp < fabsf(signal))
                m->maxamp = fabsf(signal);
            dst[i] = m->maxamp ? signal / m->maxamp : 0.0f;
        }
        m->sig_stop = 1;
        emit_block(m, dst, m->symbollen * 6);
        n += m->symbollen * 6;
    }
    return tx_finish(m, n, out, cap);
}

static int char_span(const fldi_rtty_t *m)
{
    int symbols = 1 + m->nbits +
        (m->parity != FLDI_RTTY_PARITY_NONE ? 1 : 0);

    return symbols * m->symbollen + m->stoplen;
}

int fldi_rtty_tx_begin_span(const fldi_rtty_t *m)
{
    if (m == NULL)
        return -1;
    return m->preamble_ltrs * char_span(m);
}

int fldi_rtty_tx_char_span(const fldi_rtty_t *m)
{
    int span;

    if (m == NULL)
        return -1;
    span = char_span(m);
    if (m->nbits == 5)
        span *= m->crcrlf ? 5 : 4;
    return span;
}

int fldi_rtty_tx_end_span(const fldi_rtty_t *m)
{
    int span;

    if (m == NULL)
        return -1;
    span = char_span(m) * (m->crcrlf ? 3 : 2);
    return span + m->symbollen * 6;
}

static int bit_buf_cap(float samplerate)
{
    return (int)(2.0f * samplerate / 23.0f + 1.0f);
}

static void reset_filters(fldi_rtty_t *m)
{
    float fc = m->baud / m->samplerate;

    fldi_fftfilt_create_lpf(m->mark_filt, fc);
    fldi_fftfilt_rtty(m->mark_filt, fc);
    fldi_fftfilt_create_lpf(m->space_filt, fc);
    fldi_fftfilt_rtty(m->space_filt, fc);
}

static void apply_validated(fldi_rtty_t *m, const fldi_rtty_config_t *cfg)
{
    int i;

    m->samplerate = cfg->samplerate;
    m->baud = cfg->baud;
    m->shift = cfg->shift_hz;
    m->nbits = cfg->bits;
    m->parity = cfg->parity;
    if (m->nbits == 5)
        m->parity = FLDI_RTTY_PARITY_NONE;
    m->stop_bits = cfg->stop_bits;
    m->reverse = cfg->reverse ? 1 : 0;
    m->cwi = cfg->cwi;
    m->afc_enabled = cfg->afc_enabled ? 1 : 0;
    m->afc_speed = cfg->afc_speed;
    m->afc_lo = cfg->afc_lo_hz;
    m->afc_hi = cfg->afc_hi_hz;
    m->squelch_open = cfg->squelch_open ? 1 : 0;
    m->rx_lowercase = cfg->rx_lowercase ? 1 : 0;
    m->shaped_tx = cfg->shaped_tx ? 1 : 0;
    m->txlevel_db = cfg->txlevel_db;
    m->preamble_ltrs = cfg->preamble_ltrs;
    m->autocrlf = cfg->autocrlf ? 1 : 0;
    m->autocrlf_count = cfg->autocrlf_count;
    m->crcrlf = cfg->crcrlf ? 1 : 0;
    m->uos_tx = cfg->uos_tx ? 1 : 0;
    m->uos_rx = cfg->uos_rx ? 1 : 0;
    m->filter_len = cfg->filter_len ? cfg->filter_len :
        default_filter_len(cfg->baud);
    m->symbollen = (int)(m->samplerate / m->baud + 0.5f);
    m->stoplen = (int)(m->stop_bits * m->samplerate / m->baud + 0.5f);
    fldi_rtty_set_center(m, cfg->center_hz);
    m->shift_state = FLDI_RTTY_LETTERS;
    m->rxmode = FLDI_RTTY_LETTERS;
    reset_filters(m);
    m->mark_noise = 0.0f;
    m->space_noise = 0.0f;
    m->bit = 1;
    for (i = 0; i < m->bit_cap; i++)
        m->bit_buf[i] = 0;
    m->freqerr = 0.0f;
    shaper_reset(&m->shaper1);
    shaper_reset(&m->shaper2);
    m->maxamp = 0.0f;
    m->mark_phase = 0.0f;
    m->space_phase = 0.0f;
    m->mark_mag = 0.0f;
    m->space_mag = 0.0f;
    m->mark_env = 0.0f;
    m->space_env = 0.0f;
    m->inp_ptr = 0;
    for (i = 0; i < FLDI_RTTY_MAXPIPE; i++) {
        m->mark_hist[i].re = 0.0f;
        m->mark_hist[i].im = 0.0f;
        m->space_hist[i].re = 0.0f;
        m->space_hist[i].im = 0.0f;
    }
}

static int config_char_span(const fldi_rtty_config_t *cfg, int symbollen,
    int stoplen)
{
    int parity = cfg->bits == 5 ? FLDI_RTTY_PARITY_NONE : cfg->parity;

    return (1 + cfg->bits + (parity != FLDI_RTTY_PARITY_NONE ? 1 : 0)) *
        symbollen + stoplen;
}

int fldi_rtty_apply_config(fldi_rtty_t *m, const fldi_rtty_config_t *cfg)
{
    fldi_fftfilt_t *mark_filt, *space_filt;
    int *bit_buf, bit_cap;
    float *scratch;
    shaper_t shaper1, shaper2;
    int filter_len, symbollen, stoplen, one, span, tail, scratch_cap;

    if (m == NULL || cfg == NULL || !valid_config(cfg))
        return -1;
    filter_len = cfg->filter_len ? cfg->filter_len :
        default_filter_len(cfg->baud);
    symbollen = (int)(cfg->samplerate / cfg->baud + 0.5f);
    stoplen =
        (int)(cfg->stop_bits * cfg->samplerate / cfg->baud + 0.5f);
    one = config_char_span(cfg, symbollen, stoplen);
    span = cfg->bits == 5 ? one * (cfg->crcrlf ? 5 : 4) : one;
    tail = one * (cfg->crcrlf ? 3 : 2) + symbollen * 6;
    scratch_cap = cfg->preamble_ltrs * one + (span > tail ? span : tail);
    bit_cap = bit_buf_cap(cfg->samplerate);
    mark_filt = fldi_fftfilt_alloc(filter_len);
    space_filt = fldi_fftfilt_alloc(filter_len);
    bit_buf = (int *)malloc((size_t)bit_cap * sizeof(*bit_buf));
    scratch = (float *)malloc((size_t)scratch_cap * sizeof(*scratch));
    shaper1.table = NULL;
    shaper1.size = 0;
    shaper2.table = NULL;
    shaper2.size = 0;
    if (mark_filt == NULL || space_filt == NULL || bit_buf == NULL ||
        scratch == NULL ||
        shaper_preset(&shaper1, cfg->baud, cfg->samplerate) != 0 ||
        shaper_preset(&shaper2, cfg->baud, cfg->samplerate) != 0) {
        fldi_fftfilt_free(mark_filt);
        fldi_fftfilt_free(space_filt);
        free(bit_buf);
        free(scratch);
        free(shaper1.table);
        free(shaper2.table);
        return -1;
    }
    fldi_fftfilt_free(m->mark_filt);
    fldi_fftfilt_free(m->space_filt);
    free(m->bit_buf);
    free(m->tx_scratch);
    free(m->shaper1.table);
    free(m->shaper2.table);
    m->mark_filt = mark_filt;
    m->space_filt = space_filt;
    m->bit_buf = bit_buf;
    m->bit_cap = bit_cap;
    m->tx_scratch = scratch;
    m->tx_scratch_cap = scratch_cap;
    m->shaper1 = shaper1;
    m->shaper2 = shaper2;
    apply_validated(m, cfg);
    return 0;
}

fldi_rtty_t *fldi_rtty_alloc(const fldi_rtty_config_t *cfg)
{
    fldi_rtty_config_t actual;
    fldi_rtty_t *m;

    if (cfg == NULL) {
        fldi_rtty_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_rtty_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    if (fldi_rtty_apply_config(m, cfg) != 0) {
        free(m);
        return NULL;
    }
    return m;
}

void fldi_rtty_free(fldi_rtty_t *m)
{
    if (m == NULL)
        return;
    fldi_fftfilt_free(m->mark_filt);
    fldi_fftfilt_free(m->space_filt);
    free(m->bit_buf);
    free(m->tx_scratch);
    free(m->shaper1.table);
    free(m->shaper2.table);
    free(m);
}

void fldi_rtty_reset_rx(fldi_rtty_t *m)
{
    int i;

    if (m == NULL)
        return;
    m->rxstate = RX_IDLE;
    m->rxmode = FLDI_RTTY_LETTERS;
    m->phaseacc = 0.0f;
    for (i = 0; i < m->bit_cap; i++)
        m->bit_buf[i] = 0;
    m->mark_phase = 0.0f;
    m->space_phase = 0.0f;
    m->mark_mag = 0.0f;
    m->space_mag = 0.0f;
    m->mark_env = 0.0f;
    m->space_env = 0.0f;
    m->inp_ptr = 0;
    m->lastchar = 0;
}

void fldi_rtty_set_squelch_open(fldi_rtty_t *m, int open)
{
    if (m == NULL)
        return;
    m->squelch_open = open ? 1 : 0;
}

void fldi_rtty_set_afc(fldi_rtty_t *m, int enabled)
{
    if (m == NULL)
        return;
    m->afc_enabled = enabled ? 1 : 0;
}

void fldi_rtty_set_reverse(fldi_rtty_t *m, int reverse)
{
    if (m == NULL)
        return;
    m->reverse = reverse ? 1 : 0;
}

void fldi_rtty_set_center(fldi_rtty_t *m, float hz)
{
    if (m == NULL)
        return;
    m->center = clampf(hz, m->afc_lo + m->shift / 2.0f,
        m->afc_hi - m->shift / 2.0f);
}

float fldi_rtty_center(const fldi_rtty_t *m)
{
    return m->center;
}

float fldi_rtty_freqerr(const fldi_rtty_t *m)
{
    return m->freqerr;
}

void fldi_rtty_tx_begin(fldi_rtty_t *m)
{
    if (m == NULL)
        return;
    m->phaseacc = 0.0f;
    m->preamble = 1;
}
