/* Copyright (c) 2006-2014 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * FSQ modem ported from FLDigi 4.1.23: src/fsq/fsq.cxx,
 * src/fsq/fsq_varicode.cxx, src/filters/filters.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include <fldigi/fsq.h>
#include <fldigi/fft.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define FSQ_TWOPI (2.0 * M_PI)
#define FSQ_RATE 12000
#define FSQ_FFTSIZE 4096
#define FSQ_SHIFT 256
#define FSQ_SPACING 3
#define FSQ_OFFSET 1
#define FSQ_NUMBINS 144
#define FSQ_MOVAVG 4
#define FSQ_HITS 3
#define FSQ_TXFREQ 1500.0

static const int fsq_varicode[256][2] = {
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 27, 31 }, { 0, 0 }, { 28, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 11, 30 }, { 12, 30 }, { 13, 30 },
    { 14, 30 }, { 15, 30 }, { 16, 30 }, { 17, 30 },
    { 18, 30 }, { 19, 30 }, { 20, 30 }, { 21, 30 },
    { 27, 29 }, { 22, 30 }, { 27, 0 }, { 23, 30 },
    { 10, 30 }, { 1, 30 }, { 2, 30 }, { 3, 30 },
    { 4, 30 }, { 5, 30 }, { 6, 30 }, { 7, 30 },
    { 8, 30 }, { 9, 30 }, { 24, 30 }, { 25, 30 },
    { 26, 30 }, { 0, 31 }, { 27, 30 }, { 28, 29 },
    { 0, 29 }, { 1, 29 }, { 2, 29 }, { 3, 29 },
    { 4, 29 }, { 5, 29 }, { 6, 29 }, { 7, 29 },
    { 8, 29 }, { 9, 29 }, { 10, 29 }, { 11, 29 },
    { 12, 29 }, { 13, 29 }, { 14, 29 }, { 15, 29 },
    { 16, 29 }, { 17, 29 }, { 18, 29 }, { 19, 29 },
    { 20, 29 }, { 21, 29 }, { 22, 29 }, { 23, 29 },
    { 24, 29 }, { 25, 29 }, { 26, 29 }, { 1, 31 },
    { 2, 31 }, { 3, 31 }, { 4, 31 }, { 5, 31 },
    { 9, 31 }, { 1, 0 }, { 2, 0 }, { 3, 0 },
    { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 },
    { 8, 0 }, { 9, 0 }, { 10, 0 }, { 11, 0 },
    { 12, 0 }, { 13, 0 }, { 14, 0 }, { 15, 0 },
    { 16, 0 }, { 17, 0 }, { 18, 0 }, { 19, 0 },
    { 20, 0 }, { 21, 0 }, { 22, 0 }, { 23, 0 },
    { 24, 0 }, { 25, 0 }, { 26, 0 }, { 6, 31 },
    { 7, 31 }, { 8, 31 }, { 0, 30 }, { 28, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 14, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 12, 31 }, { 10, 31 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 13, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 11, 31 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }
};

static const int fsq_varidecode[29 * 32] = {
    32, 97, 98, 99, 100, 101, 102, 103,
    104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119,
    120, 121, 122, 46, 10, 64, 126, 61,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 65, 49, 91,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 66, 50, 92,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 67, 51, 93,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 68, 52, 94,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 69, 53, 95,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 70, 54, 123,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 71, 55, 124,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 72, 56, 125,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 73, 57, 96,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 74, 48, 177,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 75, 33, 247,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 76, 34, 176,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 77, 35, 215,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 78, 36, 163,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 79, 37, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 80, 38, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 81, 39, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 82, 40, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 83, 41, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 84, 42, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 85, 43, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 86, 45, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 87, 47, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 88, 58, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 89, 59, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 90, 60, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 44, 62, 8,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 63, 0, 127
};

static const char *fsq_ascii[256] = {
    "<NUL>", "<SOH>", "<STX>", "<ETX>", "<EOT>", "<ENQ>", "<ACK>",
    "<BEL>", "<BS>", "<TAB>", "<LF>", "<VT>", "<FF>", "<CR>",
    "<SO>", "<SI>", "<DLE>", "<DC1>", "<DC2>", "<DC3>", "<DC4>",
    "<NAK>", "<SYN>", "<ETB>", "<CAN>", "<EM>", "<SUB>", "<ESC>",
    "<FS>", "<GS>", "<RS>", "<US>", " ", "!", "\"", "#", "$",
    "%", "&", "'", "(", ")", "*", "+", ",", "-", ".", "/",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ":",
    ";", "<", "=", ">", "?", "@", "A", "B", "C", "D", "E",
    "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P",
    "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "[",
    "\\", "]", "^", "_", "`", "a", "b", "c", "d", "e", "f",
    "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q",
    "r", "s", "t", "u", "v", "w", "x", "y", "z", "{", "|",
    "}", "~", "<DEL>", "<128>", "<129>", "<130>", "<131>",
    "<132>", "<133>", "<134>", "<135>", "<136>", "<137>",
    "<138>", "<139>", "<140>", "<141>", "<142>", "<143>",
    "<144>", "<145>", "<146>", "<147>", "<148>", "<149>",
    "<150>", "<151>", "<152>", "<153>", "<154>", "<155>",
    "<156>", "<157>", "<158>", "<159>", "<160>", "<161>",
    "<162>", "\xc2\xa3", "<164>", "<165>", "<166>", "<167>",
    "<168>", "<169>", "<170>", "<171>", "<172>", "<173>",
    "<174>", "<175>", "\xc2\xb0", "\xc2\xb1", "<178>", "<179>",
    "<180>", "<181>", "<182>", "<183>", "<184>", "<185>",
    "<186>", "<187>", "<188>", "<189>", "<190>", "<191>",
    "<192>", "<193>", "<194>", "<195>", "<196>", "<197>",
    "<198>", "<199>", "<200>", "<201>", "<202>", "<203>",
    "<204>", "<205>", "<206>", "<207>", "<208>", "<209>",
    "<210>", "<211>", "<212>", "<213>", "<214>", "\xc3\x97",
    "<216>", "<217>", "<218>", "<219>", "<220>", "<221>",
    "<222>", "<223>", "<224>", "<225>", "<226>", "<227>",
    "<228>", "<229>", "<230>", "<231>", "<232>", "<233>",
    "<234>", "<235>", "<236>", "<237>", "<238>", "<239>",
    "<240>", "<241>", "<242>", "<243>", "<244>", "<245>",
    "<246>", "\xc3\xb7", "<248>", "<249>", "<250>", "<251>",
    "<252>", "<253>", "<254>", "<255>"
};

static double fsq_blackman(double x)
{
    return 0.42 - 0.50 * cos(2 * M_PI * x) +
        0.08 * cos(4 * M_PI * x);
}

typedef struct {
    int len;
    int ptr;
    int empty;
    double out;
    double buf[64];
} fsq_movavg;

static void fsq_movavg_setlen(fsq_movavg *a, int len)
{
    a->len = len;
    a->empty = 1;
}

static void fsq_movavg_reset(fsq_movavg *a)
{
    a->empty = 1;
}

static double fsq_movavg_run(fsq_movavg *a, double v)
{
    int i;

    if (a->empty) {
        a->empty = 0;
        a->out = 0;
        for (i = 0; i < a->len; i++) {
            a->buf[i] = v;
            a->out += v;
        }
        a->ptr = 0;
        return v;
    }
    a->out = a->out - a->buf[a->ptr] + v;
    a->buf[a->ptr] = v;
    if (++a->ptr >= a->len)
        a->ptr = 0;
    return a->out / a->len;
}

static void fsq_crc_sval(const char *s, char out[3])
{
    unsigned char val = 0x00;
    size_t i, n = strlen(s);

    for (i = 0; i < n; i++) {
        unsigned int crc;
        int j;

        val ^= (unsigned char)s[i];
        crc = val;
        for (j = 0; j < 8; j++)
            crc = ((crc << 1) & 0xFF) ^
                ((crc & 0x80) ? 0x07 : 0);
        val = (unsigned char)crc;
    }
    snprintf(out, 3, "%02x", val);
}

struct fldi_fsq {
    fldi_fsq_config_t cfg;
    double frequency;
    double bandwidth;
    double txlevel;
    int symlen;
    int basetone;
    int tx_basetone;
    fldi_fft_cc_t *fft;
    fldi_complex_f *fftin;
    fldi_complex_f *fftout;
    fsq_movavg snfilt;
    fsq_movavg binfilt[FSQ_NUMBINS];
    double rx_stream[FSQ_FFTSIZE + FSQ_SHIFT];
    double a_blackman[FSQ_FFTSIZE];
    double tones[FSQ_NUMBINS];
    int nibbles[199];
    int bkptr;
    int peak;
    int prev_peak;
    int last_peak;
    int peak_counter;
    int symbol;
    int prev_symbol;
    int curr_nibble;
    int prev_nibble;
    double metric;
    double s2n;
    int ch_open;
    int b_bot;
    int b_eol;
    int b_eot;
    char lfpair[2];
    char bstrng[3];
    int tone;
    int prevtone;
    double txphase;
    int send_bot;
};

void fldi_fsq_default_config(fldi_fsq_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->variant = FLDI_FSQ_45;
    cfg->center_hz = 1500.0f;
    cfg->txlevel_db = -3.0f;
    cfg->squelch_on = 0;
    cfg->squelch_level = 5.0;
    cfg->directed = 0;
    cfg->callsign[0] = '\0';
}

int fldi_fsq_native_rate(fldi_fsq_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_FSQ_VARIANT_COUNT)
        return -1;
    return FSQ_RATE;
}

static int fsq_valid(const fldi_fsq_config_t *cfg)
{
    size_t i;

    if (cfg == NULL)
        return 0;
    if (cfg->variant < 0 ||
        cfg->variant >= FLDI_FSQ_VARIANT_COUNT)
        return 0;
    if (!(cfg->center_hz >= 0.0f && cfg->center_hz <= 4000.0f))
        return 0;
    for (i = 0; i <= FLDI_FSQ_CALLSIGN_MAX; i++) {
        if (cfg->callsign[i] == '\0')
            return 1;
    }
    return 0;
}

static void fsq_set_freq(fldi_fsq_t *m, double f)
{
    int incr;

    m->frequency = f;
    m->basetone = (int)ceil((m->frequency - m->bandwidth / 2) *
        FSQ_FFTSIZE / FSQ_RATE);
    m->tx_basetone = (int)ceil((FSQ_TXFREQ - m->bandwidth / 2) *
        FSQ_FFTSIZE / FSQ_RATE);
    incr = m->basetone % FSQ_SPACING;
    m->basetone -= incr;
    m->tx_basetone -= incr;
}

static void fsq_build(fldi_fsq_t *m)
{
    int i;

    switch (m->cfg.variant) {
    case FLDI_FSQ_15:
        m->symlen = 8192;
        break;
    case FLDI_FSQ_20:
        m->symlen = 6144;
        break;
    case FLDI_FSQ_30:
        m->symlen = 4096;
        break;
    case FLDI_FSQ_60:
        m->symlen = 2048;
        break;
    default:
        m->symlen = 3072;
        break;
    }
    for (i = 0; i < 199; i++) {
        int nibble = (int)floor(0.5 + (i - 99) / 3.0);

        if (nibble < 0)
            nibble += 33;
        if (nibble > 32)
            nibble -= 33;
        nibble--;
        m->nibbles[i] = nibble;
    }
    for (i = 0; i < FSQ_FFTSIZE; i++)
        m->a_blackman[i] =
            fsq_blackman(1.0 * i / FSQ_FFTSIZE);
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    m->bandwidth = 33 * FSQ_SPACING * FSQ_RATE / FSQ_FFTSIZE;
    fsq_set_freq(m, m->cfg.center_hz);
}

static void fsq_rx_reset(fldi_fsq_t *m)
{
    int i;

    m->bandwidth = 33 * FSQ_SPACING * FSQ_RATE / FSQ_FFTSIZE;
    m->bkptr = 0;
    m->peak_counter = 0;
    m->peak = 0;
    m->last_peak = 0;
    m->prev_peak = -1;
    m->symbol = 0;
    m->prev_symbol = -1000;
    m->curr_nibble = 0;
    m->prev_nibble = 0;
    m->metric = 0.0;
    m->s2n = 0.0;
    m->ch_open = 0;
    m->b_bot = 0;
    m->b_eol = 0;
    m->b_eot = 0;
    m->lfpair[0] = '0';
    m->lfpair[1] = '1';
    m->bstrng[0] = '0';
    m->bstrng[1] = '1';
    m->bstrng[2] = '2';
    memset(m->rx_stream, 0, sizeof(m->rx_stream));
    for (i = 0; i < FSQ_NUMBINS; i++) {
        m->tones[i] = 0.0;
        fsq_movavg_reset(&m->binfilt[i]);
    }
    fsq_movavg_reset(&m->snfilt);
    fsq_set_freq(m, m->cfg.center_hz);
}

fldi_fsq_t *fldi_fsq_alloc(const fldi_fsq_config_t *cfg)
{
    fldi_fsq_config_t use;
    fldi_fsq_t *m;
    int i;

    if (cfg == NULL) {
        fldi_fsq_default_config(&use);
        cfg = &use;
    }
    if (!fsq_valid(cfg))
        return NULL;
    m = (fldi_fsq_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    m->fft = fldi_fft_cc_alloc(FSQ_FFTSIZE);
    if (m->fft == NULL) {
        free(m);
        return NULL;
    }
    m->fftin = (fldi_complex_f *)malloc(FSQ_FFTSIZE *
        sizeof(*m->fftin));
    m->fftout = (fldi_complex_f *)malloc(FSQ_FFTSIZE *
        sizeof(*m->fftout));
    if (m->fftin == NULL || m->fftout == NULL) {
        free(m->fftin);
        free(m->fftout);
        fldi_fft_cc_free(m->fft);
        free(m);
        return NULL;
    }
    fsq_movavg_setlen(&m->snfilt, 64);
    for (i = 0; i < FSQ_NUMBINS; i++)
        fsq_movavg_setlen(&m->binfilt[i], FSQ_MOVAVG);
    fsq_build(m);
    fsq_rx_reset(m);
    m->tone = 0;
    m->prevtone = 0;
    m->txphase = 0;
    m->send_bot = 1;
    return m;
}

void fldi_fsq_free(fldi_fsq_t *m)
{
    if (m == NULL)
        return;
    free(m->fftin);
    free(m->fftout);
    fldi_fft_cc_free(m->fft);
    free(m);
}

int fldi_fsq_apply_config(fldi_fsq_t *m,
    const fldi_fsq_config_t *cfg)
{
    if (m == NULL || !fsq_valid(cfg))
        return -1;
    m->cfg = *cfg;
    fsq_build(m);
    fsq_rx_reset(m);
    m->tone = 0;
    m->prevtone = 0;
    m->txphase = 0;
    m->send_bot = 1;
    return 0;
}

void fldi_fsq_reset_rx(fldi_fsq_t *m)
{
    if (m == NULL)
        return;
    fsq_rx_reset(m);
}

static int fsq_squelch_open(fldi_fsq_t *m)
{
    return m->ch_open || m->metric >= m->cfg.squelch_level;
}

static void fsq_emit(fldi_fsq_t *m, char *out, int cap,
    int *produced, const char *s)
{
    size_t i, n = strlen(s);

    (void)m;
    for (i = 0; i < n; i++) {
        if (*produced < cap)
            out[*produced] = s[i];
        (*produced)++;
    }
}

static void fsq_lf_check(fldi_fsq_t *m, int ch)
{
    m->lfpair[0] = m->lfpair[1];
    m->lfpair[1] = (char)(0xFF & ch);
    m->bstrng[0] = m->bstrng[1];
    m->bstrng[1] = m->bstrng[2];
    m->bstrng[2] = (char)(0xFF & ch);
    m->b_bot = 0;
    m->b_eol = 0;
    m->b_eot = 0;
    if (m->bstrng[0] == ' ' && m->bstrng[1] == ' ' &&
        m->bstrng[2] == '\b')
        m->b_eot = 1;
    else if (m->lfpair[0] == ' ' && m->lfpair[1] == '\n')
        m->b_bot = 1;
    else if (m->lfpair[0] == '\n' && m->lfpair[1] == ' ')
        m->b_eol = 1;
}

static void fsq_process_symbol(fldi_fsq_t *m, int sym,
    char *out, int cap, int *produced)
{
    int nibble;
    int curr_ch = -1;

    m->symbol = sym;
    nibble = m->symbol - m->prev_symbol;
    if (nibble < -99 || nibble > 99) {
        m->prev_symbol = sym;
        return;
    }
    nibble = m->nibbles[nibble + 99];
    if (nibble >= 0) {
        m->curr_nibble = nibble;
        if (m->prev_nibble < 29 && m->curr_nibble < 29)
            curr_ch = fsq_varidecode[m->prev_nibble];
        else if (m->prev_nibble < 29 && m->curr_nibble > 28 &&
            m->curr_nibble < 32)
            curr_ch = fsq_varidecode[m->prev_nibble * 32 +
                m->curr_nibble];
        if (curr_ch > 0) {
            fsq_lf_check(m, curr_ch);
            if (m->b_bot)
                m->ch_open = 1;
            if (fsq_squelch_open(m)) {
                fsq_emit(m, out, cap, produced,
                    fsq_ascii[curr_ch & 0xFF]);
                if (curr_ch == '\n')
                    fsq_emit(m, out, cap, produced, "\n");
            }
            if (m->b_eot &&
                (fsq_squelch_open(m) || !m->cfg.squelch_on))
                m->ch_open = 0;
            if (fsq_squelch_open(m) && (m->b_eot || m->b_eol))
                m->ch_open = 0;
        }
        m->prev_nibble = m->curr_nibble;
    }
    m->prev_symbol = sym;
}

static void fsq_process_tones(fldi_fsq_t *m,
    const fldi_complex_f *bins, char *out, int cap,
    int *produced)
{
    int firstbin = (int)(m->frequency * FSQ_FFTSIZE /
        FSQ_RATE - FSQ_NUMBINS / 2);
    double max = 0;
    int peak = FSQ_NUMBINS / 2;
    int i;
    int minbin = FSQ_NUMBINS / 2;
    double min = 3.0e8;
    double sigval;

    for (i = 0; i < FSQ_NUMBINS; i++) {
        double val = (double)bins[i + firstbin].re *
            (double)bins[i + firstbin].re +
            (double)bins[i + firstbin].im *
            (double)bins[i + firstbin].im;

        m->tones[i] = fsq_movavg_run(&m->binfilt[i], val);
        if (m->tones[i] > max) {
            max = m->tones[i];
            peak = i;
        }
        if (m->tones[i] < min) {
            min = m->tones[i];
            minbin = i;
        }
    }
    sigval = m->tones[peak - 1 < 0 ? FSQ_NUMBINS - 1 : peak - 1] +
        m->tones[peak] +
        m->tones[peak + 1 == FSQ_NUMBINS ? 0 : peak + 1];
    min = m->tones[minbin - 1 < 0 ? FSQ_NUMBINS - 1 :
        minbin - 1] + m->tones[minbin] +
        m->tones[minbin + 1 == FSQ_NUMBINS ? 0 : minbin + 1];
    if (min == 0)
        min = 1e-10;
    m->s2n = 10 * log10(fsq_movavg_run(&m->snfilt,
        sigval / min)) - 34.0 + FSQ_MOVAVG / 4;
    if (m->s2n <= 0)
        m->metric = 2 * (25 + m->s2n);
    if (m->s2n > 0)
        m->metric = 50 * (1 + m->s2n / 45);
    if (m->metric < 0)
        m->metric = 0;
    else if (m->metric > 100)
        m->metric = 100;
    if (m->metric < m->cfg.squelch_level && m->ch_open)
        m->ch_open = 0;
    if (peak == m->prev_peak)
        m->peak_counter++;
    else
        m->peak_counter = 0;
    if (m->peak_counter >= FSQ_HITS && peak != m->last_peak &&
        (fsq_squelch_open(m) || !m->cfg.squelch_on)) {
        fsq_process_symbol(m, peak, out, cap, produced);
        m->peak_counter = 0;
        m->last_peak = peak;
    }
    m->prev_peak = peak;
}

int fldi_fsq_rx_feed(fldi_fsq_t *m, const float *samples,
    int n, char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        m->rx_stream[FSQ_FFTSIZE + m->bkptr] = samples[i];
        m->bkptr++;
        if (m->bkptr == FSQ_SHIFT) {
            int k;

            m->bkptr = 0;
            memmove(m->rx_stream,
                &m->rx_stream[FSQ_SHIFT],
                FSQ_FFTSIZE * sizeof(*m->rx_stream));
            for (k = 0; k < FSQ_FFTSIZE; k++) {
                double d = m->rx_stream[k] * m->a_blackman[k];

                m->fftin[k].re = (float)d;
                m->fftin[k].im = (float)d;
            }
            fldi_fft_cc_forward(m->fft, m->fftin, m->fftout);
            fsq_process_tones(m, m->fftout, out, cap,
                &produced);
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_fsq_rx_max_chars(const fldi_fsq_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / FSQ_SHIFT * 5 + 16;
}

static int fsq_send_tone(fldi_fsq_t *m, int tone, float *out,
    int cap)
{
    double phaseincr;
    double freq;
    int i;

    freq = (m->tx_basetone + tone * FSQ_SPACING) * FSQ_RATE /
        FSQ_FFTSIZE;
    phaseincr = 2.0 * M_PI * freq / FSQ_RATE;
    m->prevtone = tone;
    if (cap < m->symlen)
        return -2;
    for (i = 0; i < m->symlen; i++) {
        double v = cos(m->txphase) * m->txlevel;

        m->txphase -= phaseincr;
        if (m->txphase < 0)
            m->txphase += FSQ_TWOPI;
        if (v > 0.95)
            v = 0.95;
        else if (v < -0.95)
            v = -0.95;
        out[i] = (float)v;
    }
    return m->symlen;
}

static int fsq_send_symbol(fldi_fsq_t *m, int sym, float *out,
    int cap)
{
    m->tone = (m->prevtone + sym + FSQ_OFFSET) % 33;
    return fsq_send_tone(m, m->tone, out, cap);
}

static int fsq_send_char(fldi_fsq_t *m, int ch, float *out,
    int cap)
{
    int total = 0, n;

    if (ch == 0) {
        n = fsq_send_symbol(m, 28, out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
        n = fsq_send_symbol(m, 30, out + total, cap - total);
        if (n < 0)
            return n;
        return total + n;
    }
    n = fsq_send_symbol(m, fsq_varicode[ch][0], out + total,
        cap - total);
    if (n < 0)
        return n;
    total += n;
    if (fsq_varicode[ch][1] > 28) {
        n = fsq_send_symbol(m, fsq_varicode[ch][1],
            out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
    }
    return total;
}

static int fsq_send_string(fldi_fsq_t *m, const char *s,
    float *out, int cap)
{
    int total = 0;

    while (*s) {
        int n = fsq_send_char(m, *s & 0xFF, out + total,
            cap - total);

        if (n < 0)
            return n;
        total += n;
        s++;
    }
    return total;
}

int fldi_fsq_tx_begin(fldi_fsq_t *m, float *out, int cap)
{
    char crc[3];
    int total = 0, n;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    n = fsq_send_string(m, "  \n", out + total, cap - total);
    if (n < 0)
        return n;
    total += n;
    n = fsq_send_string(m, m->cfg.callsign, out + total,
        cap - total);
    if (n < 0)
        return n;
    total += n;
    n = fsq_send_char(m, ':', out + total, cap - total);
    if (n < 0)
        return n;
    total += n;
    if (m->cfg.directed) {
        fsq_crc_sval(m->cfg.callsign, crc);
        n = fsq_send_string(m, crc, out + total, cap - total);
        if (n < 0)
            return n;
        total += n;
    }
    m->send_bot = 0;
    return total;
}

int fldi_fsq_tx_putc(fldi_fsq_t *m, int c, float *out,
    int cap)
{
    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return fsq_send_char(m, c, out, cap);
}

int fldi_fsq_tx_idle(fldi_fsq_t *m, float *out, int cap)
{
    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    return fsq_send_char(m, 0, out, cap);
}

int fldi_fsq_tx_end(fldi_fsq_t *m, float *out, int cap)
{
    int total = 0, n, i;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    n = fsq_send_string(m, m->cfg.directed ? "  \b  " : "\n ",
        out + total, cap - total);
    if (n < 0)
        return n;
    total += n;
    if (cap - total < 64)
        return -2;
    for (i = 0; i < 64; i++)
        out[total + i] = 0.0f;
    return total + 64;
}

int fldi_fsq_tx_begin_span(const fldi_fsq_t *m)
{
    if (m == NULL)
        return -1;
    return ((int)strlen(m->cfg.callsign) + 7) * 2 * m->symlen;
}

int fldi_fsq_tx_char_span(const fldi_fsq_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->symlen;
}

int fldi_fsq_tx_idle_span(const fldi_fsq_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * m->symlen;
}

int fldi_fsq_tx_end_span(const fldi_fsq_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * 5 * m->symlen + 64;
}
