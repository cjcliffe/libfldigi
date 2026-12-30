/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ported from FLDigi by Dave Freese, W1HKJ, and contributors.
 * Upstream: src/cw_rtty/cw.cxx and src/cw_rtty/morse.cxx,
 * FLDigi 4.1.23. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fldigi/cw.h>
#include <fldigi/fftfilt.h>

#define FLDI_CW_TWOPI 6.283185307179586
#define FLDI_CW_PI 3.141592653589793
#define FLDI_CW_FFT_SIZE 2048
#define FLDI_CW_DEC_RATIO 16
#define FLDI_CW_TRACKING_SIZE 16
#define FLDI_CW_MAX_ELEMENTS 6
#define FLDI_CW_WGT_SIZE 7
#define FLDI_CW_SIGLIMIT 0.95f

enum {
    RS_IDLE = 0,
    RS_IN_TONE,
    RS_AFTER_TONE
};

enum {
    EV_KEYDOWN = 0,
    EV_KEYUP,
    EV_QUERY
};

typedef struct {
    int enabled;
    const char *chr;
    const char *prt;
    const char *rpr;
} morse_entry_t;

/* Verbatim from upstream cMorse::cw_table; the enabled flags and
 * the first nine chr entries resolve from configuration. */
static const morse_entry_t morse_table[] = {
    {1, "=", "<BT>", "-...-"},
    {0, "~", "<AA>", ".-.-"},
    {1, "<", "<AS>", ".-..."},
    {1, ">", "<AR>", ".-.-."},
    {1, "%", "<SK>", "...-.-"},
    {1, "+", "<KN>", "-.--."},
    {1, "&", "<INT>", "..-.-"},
    {1, "{", "<HM>", "....--"},
    {1, "}", "<VE>", "...-."},
    {1, "A", "A", ".-"},
    {1, "B", "B", "-..."},
    {1, "C", "C", "-.-."},
    {1, "D", "D", "-.."},
    {1, "E", "E", "."},
    {1, "F", "F", "..-."},
    {1, "G", "G", "--."},
    {1, "H", "H", "...."},
    {1, "I", "I", ".."},
    {1, "J", "J", ".---"},
    {1, "K", "K", "-.-"},
    {1, "L", "L", ".-.."},
    {1, "M", "M", "--"},
    {1, "N", "N", "-."},
    {1, "O", "O", "---"},
    {1, "P", "P", ".--."},
    {1, "Q", "Q", "--.-"},
    {1, "R", "R", ".-."},
    {1, "S", "S", "..."},
    {1, "T", "T", "-"},
    {1, "U", "U", "..-"},
    {1, "V", "V", "...-"},
    {1, "W", "W", ".--"},
    {1, "X", "X", "-..-"},
    {1, "Y", "Y", "-.--"},
    {1, "Z", "Z", "--.."},
    {1, "a", "A", ".-"},
    {1, "b", "B", "-..."},
    {1, "c", "C", "-.-."},
    {1, "d", "D", "-.."},
    {1, "e", "E", "."},
    {1, "f", "F", "..-."},
    {1, "g", "G", "--."},
    {1, "h", "H", "...."},
    {1, "i", "I", ".."},
    {1, "j", "J", ".---"},
    {1, "k", "K", "-.-"},
    {1, "l", "L", ".-.."},
    {1, "m", "M", "--"},
    {1, "n", "N", "-."},
    {1, "o", "O", "---"},
    {1, "p", "P", ".--."},
    {1, "q", "Q", "--.-"},
    {1, "r", "R", ".-."},
    {1, "s", "S", "..."},
    {1, "t", "T", "-"},
    {1, "u", "U", "..-"},
    {1, "v", "V", "...-"},
    {1, "w", "W", ".--"},
    {1, "x", "X", "-..-"},
    {1, "y", "Y", "-.--"},
    {1, "z", "Z", "--.."},
    {1, "0", "0", "-----"},
    {1, "1", "1", ".----"},
    {1, "2", "2", "..---"},
    {1, "3", "3", "...--"},
    {1, "4", "4", "....-"},
    {1, "5", "5", "....."},
    {1, "6", "6", "-...."},
    {1, "7", "7", "--..."},
    {1, "8", "8", "---.."},
    {1, "9", "9", "----."},
    {1, "\\", "\\", ".-..-."},
    {1, "\'", "'", ".----."},
    {1, "$", "$", "...-..-"},
    {1, "(", "(", "-.--."},
    {1, ")", ")", "-.--.-"},
    {1, ",", ",", "--..--"},
    {1, "-", "-", "-....-"},
    {1, ".", ".", ".-.-.-"},
    {1, "/", "/", "-..-."},
    {1, ":", ":", "---..."},
    {1, ";", ";", "-.-.-."},
    {1, "?", "?", "..--.."},
    {1, "_", "_", "..--.-"},
    {1, "@", "@", ".--.-."},
    {1, "!", "!", "-.-.--"},
    {1, "\xc3\x84", "\xc3\x84", ".-.-"},
    {1, "\xc3\xa4", "\xc3\x84", ".-.-"},
    {0, "\xc3\x86", "\xc3\x86", ".-.-"},
    {0, "\xc3\xa6", "\xc3\x86", ".-.-"},
    {0, "\xc3\x85", "\xc3\x85", ".--.-"},
    {0, "\xc3\xa5", "\xc3\x85", ".--.-"},
    {1, "\xc3\x87", "\xc3\x87", "-.-.."},
    {1, "\xc3\xa7", "\xc3\x87", "-.-.."},
    {0, "\xc3\x88", "\xc3\x88", ".-..-"},
    {0, "\xc3\xa8", "\xc3\x88", ".-..-"},
    {1, "\xc3\x89", "\xc3\x89", "..-.."},
    {1, "\xc3\xa9", "\xc3\x89", "..-.."},
    {0, "\xc3\x93", "\xc3\x93", "---."},
    {0, "\xc3\xb3", "\xc3\x93", "---."},
    {1, "\xc3\x96", "\xc3\x96", "---."},
    {1, "\xc3\xb6", "\xc3\x96", "---."},
    {0, "\xc3\x98", "\xc3\x98", "---."},
    {0, "\xc3\xb8", "\xc3\x98", "---."},
    {1, "\xc3\x91", "\xc3\x91", "--.--"},
    {1, "\xc3\xb1", "\xc3\x91", "--.--"},
    {1, "\xc3\x9c", "\xc3\x9c", "..--"},
    {1, "\xc3\xbc", "\xc3\x9c", "..--"},
    {0, "\xc3\x9b", "\xc3\x9b", "..--"},
    {0, "\xc3\xbb", "\xc3\x9b", "..--"},
    {0, "", "", ""}
};

typedef struct {
    const char *rpr;
    float wgt[FLDI_CW_WGT_SIZE];
} som_entry_t;

/* Verbatim from upstream cw::som_table. */
static const som_entry_t som_table[] = {
    {"-...-", {1.0f, 0.33f, 0.33f, 0.33f, 1.0f, 0, 0}},
    {".-.-", {0.33f, 1.0f, 0.33f, 1.0f, 0, 0, 0}},
    {".-...", {0.33f, 1.0f, 0.33f, 0.33f, 0.33f, 0, 0}},
    {".-.-.", {0.33f, 1.0f, 0.33f, 1.0f, 0.33f, 0, 0}},
    {"...-.-", {0.33f, 0.33f, 0.33f, 1.0f, 0.33f, 1.0f, 0}},
    {"-.--.", {1.0f, 0.33f, 1.0f, 1.0f, 0.33f, 0, 0}},
    {"..-.-", {0.33f, 0.33f, 1.0f, 0.33f, 1.0f, 0, 0}},
    {"....--", {0.33f, 0.33f, 0.33f, 0.33f, 1.0f, 1.0f, 0}},
    {"...-.", {0.33f, 0.33f, 0.33f, 1.0f, 0.33f, 0, 0}},
    {".-", {0.33f, 1.0f, 0, 0, 0, 0, 0}},
    {"-...", {1.0f, 0.33f, 0.33f, 0.33f, 0, 0, 0}},
    {"-.-.", {1.0f, 0.33f, 1.0f, 0.33f, 0, 0, 0}},
    {"-..", {1.0f, 0.33f, 0.33f, 0, 0, 0, 0}},
    {".", {0.33f, 0, 0, 0, 0, 0, 0}},
    {"..-.", {0.33f, 0.33f, 1.0f, 0.33f, 0, 0, 0}},
    {"--.", {1.0f, 1.0f, 0.33f, 0, 0, 0, 0}},
    {"....", {0.33f, 0.33f, 0.33f, 0.33f, 0, 0, 0}},
    {"..", {0.33f, 0.33f, 0, 0, 0, 0, 0}},
    {".---", {0.33f, 1.0f, 1.0f, 1.0f, 0, 0, 0}},
    {"-.-", {1.0f, 0.33f, 1.0f, 0, 0, 0, 0}},
    {".-..", {0.33f, 1.0f, 0.33f, 0.33f, 0, 0, 0}},
    {"--", {1.0f, 1.0f, 0, 0, 0, 0, 0}},
    {"-.", {1.0f, 0.33f, 0, 0, 0, 0, 0}},
    {"---", {1.0f, 1.0f, 1.0f, 0, 0, 0, 0}},
    {".--.", {0.33f, 1.0f, 1.0f, 0.33f, 0, 0, 0}},
    {"--.-", {1.0f, 1.0f, 0.33f, 1.0f, 0, 0, 0}},
    {".-.", {0.33f, 1.0f, 0.33f, 0, 0, 0, 0}},
    {"...", {0.33f, 0.33f, 0.33f, 0, 0, 0, 0}},
    {"-", {1.0f, 0, 0, 0, 0, 0, 0}},
    {"..-", {0.33f, 0.33f, 1.0f, 0, 0, 0, 0}},
    {"...-", {0.33f, 0.33f, 0.33f, 1.0f, 0, 0, 0}},
    {".--", {0.33f, 1.0f, 1.0f, 0, 0, 0, 0}},
    {"-..-", {1.0f, 0.33f, 0.33f, 1.0f, 0, 0, 0}},
    {"-.--", {1.0f, 0.33f, 1.0f, 1.0f, 0, 0, 0}},
    {"--..", {1.0f, 1.0f, 0.33f, 0.33f, 0, 0, 0}},
    {"-----", {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0}},
    {".----", {0.33f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0}},
    {"..---", {0.33f, 0.33f, 1.0f, 1.0f, 1.0f, 0, 0}},
    {"...--", {0.33f, 0.33f, 0.33f, 1.0f, 1.0f, 0, 0}},
    {"....-", {0.33f, 0.33f, 0.33f, 0.33f, 1.0f, 0, 0}},
    {".....", {0.33f, 0.33f, 0.33f, 0.33f, 0.33f, 0, 0}},
    {"-....", {1.0f, 0.33f, 0.33f, 0.33f, 0.33f, 0, 0}},
    {"--...", {1.0f, 1.0f, 0.33f, 0.33f, 0.33f, 0, 0}},
    {"---..", {1.0f, 1.0f, 1.0f, 0.33f, 0.33f, 0, 0}},
    {"----.", {1.0f, 1.0f, 1.0f, 1.0f, 0.33f, 0, 0}},
    {".-..-.", {0.33f, 1.0f, 0.33f, 0.33f, 1.0f, 0.33f, 0}},
    {".----.", {0.33f, 1.0f, 1.0f, 1.0f, 1.0f, 0.33f, 0}},
    {"...-..-", {0.33f, 0.33f, 0.33f, 1.0f, 0.33f, 0.33f, 1.0f}},
    {"-.---.", {1.0f, 0.33f, 1.0f, 1.0f, 0.33f, 0, 0}},
    {"-.--.-", {1.0f, 0.33f, 1.0f, 1.0f, 0.33f, 1.0f, 0}},
    {"--..--", {1.0f, 1.0f, 0.33f, 0.33f, 1.0f, 1.0f, 0}},
    {"-....-", {1.0f, 0.33f, 0.33f, 0.33f, 0.33f, 1.0f, 0}},
    {".-.-.-", {0.33f, 1.0f, 0.33f, 1.0f, 0.33f, 1.0f, 0}},
    {"-..-.", {1.0f, 0.33f, 0.33f, 1.0f, 0.33f, 0, 0}},
    {"---...", {1.0f, 1.0f, 1.0f, 0.33f, 0.33f, 0.33f, 0}},
    {"-.-.-.", {1.0f, 0.33f, 1.0f, 0.33f, 1.0f, 0.33f, 0}},
    {"..--..", {0.33f, 0.33f, 1.0f, 1.0f, 0.33f, 0.33f, 0}},
    {"..--.-", {0.33f, 0.33f, 1.0f, 1.0f, 0.33f, 1.0f, 0}},
    {".--.-.", {0.33f, 1.0f, 1.0f, 0.33f, 1.0f, 0.33f, 0}},
    {"-.-.--", {1.0f, 0.33f, 1.0f, 0.33f, 1.0f, 1.0f, 0}},
    {".-.-", {0.33f, 1.0f, 0.33f, 1.0f, 0, 0, 0}},
    {".--.-", {0.33f, 1.0f, 1.0f, 0.33f, 1.0f, 0, 0}},
    {"-.-..", {1.0f, 0.33f, 1.0f, 0.33f, 0.33f, 0, 0}},
    {".-..-", {0.33f, 1.0f, 0.33f, 0.33f, 1.0f, 0, 0}},
    {"..-..", {0.33f, 0.33f, 1.0f, 0.33f, 0.33f, 0, 0}},
    {"---.", {1.0f, 1.0f, 1.0f, 0.33f, 0, 0, 0}},
    {"--.--", {1.0f, 1.0f, 0.33f, 1.0f, 1.0f, 0, 0}},
    {"..--", {0.33f, 0.33f, 1.0f, 1.0f, 0, 0, 0}},
    {"", {0.0f, 0, 0, 0, 0, 0, 0}}
};

static const char default_prosigns[9] = {
    '=', '~', '<', '>', '%', '+', '&', '{', '}'
};

typedef struct {
    double *buf;
    int len;
    int ptr;
    double out;
    int empty;
} movavg_t;

static void movavg_init(movavg_t *a, double *buf, int len)
{
    a->buf = buf;
    a->len = len;
    a->ptr = 0;
    a->out = 0.0;
    a->empty = 1;
}

static double movavg_run(movavg_t *a, double v)
{
    int i;

    if (a->empty) {
        for (i = 0; i < a->len; i++)
            a->buf[i] = v;
        a->out = (double)a->len * v;
        a->empty = 0;
        return v;
    }
    a->out = a->out - a->buf[a->ptr] + v;
    a->buf[a->ptr] = v;
    a->ptr = (a->ptr + 1) % a->len;
    return a->out / (double)a->len;
}

typedef struct {
    int enabled;
    char chr[5];
    const char *prt;
    const char *rpr;
} morse_live_t;

#define MORSE_ROWS \
    ((int)(sizeof(morse_table) / sizeof(morse_table[0])))

struct fldi_cw {
    float samplerate;
    float center;
    double wpm;
    double farnsworth_wpm;
    int use_farnsworth;
    float bandwidth;
    int matched_filter;
    int track;
    int attack;
    int decay;
    double dash2dot;
    double risetime_ms;
    int edge_shape;
    double pre_ms;
    double post_ms;
    double qsk_risetime_ms;
    float txlevel_db;
    int prosign_display;
    char noise_char;
    int use_som;
    int squelch_open;

    double kwpm;
    int symbollen;
    long send_dot_length;
    long send_dash_length;
    float *keyshape;
    int knum;
    int kpre;
    int kpost;
    float tc;
    float tch;
    float twd;
    float dash_weight;

    fldi_fftfilt_t *filter;
    double *bit_buf;
    movavg_t bitfilter;
    double tracking_buf[FLDI_CW_TRACKING_SIZE];
    movavg_t trackingfilter;

    double fft_phase;
    double nco_phase;
    int rxstate;
    unsigned int smpl_ctr;
    unsigned int start;
    unsigned int end;
    long two_dots;
    int receive_speed;
    long receive_dot_length;
    long receive_dash_length;
    long noise_threshold;
    double sig_avg;
    double noise_floor;
    double agc_peak;
    double upper;
    double lower;
    char rep_buf[8];
    int rep_len;
    float cw_buffer[512];
    int cw_ptr;
    int space_sent;
    unsigned int last_element;
    morse_live_t table[MORSE_ROWS];
    char utf8[8];
    int utf8_len;

    float *tx_scratch;
    int tx_scratch_cap;
    int first_char;
};

void fldi_cw_default_table(fldi_cw_table_t *table)
{
    table->a_umlaut = 1;
    table->a_aelig = 0;
    table->a_ring = 1;
    table->c_cedilla = 1;
    table->e_grave = 1;
    table->e_acute = 1;
    table->o_acute = 0;
    table->o_umlaut = 1;
    table->o_slash = 0;
    table->n_tilde = 1;
    table->u_umlaut = 1;
    table->u_circ = 0;
    table->backslash = 1;
    table->single_quote = 1;
    table->dollar_sign = 1;
    table->open_paren = 1;
    table->close_paren = 1;
    table->colon = 1;
    table->semi_colon = 1;
    table->underscore = 1;
    table->at_symbol = 1;
    table->exclamation = 1;
}

void fldi_cw_default_config(fldi_cw_config_t *cfg)
{
    cfg->samplerate = 8000.0f;
    cfg->center_hz = 1500.0f;
    cfg->wpm = 18.0;
    cfg->farnsworth_wpm = 18.0;
    cfg->use_farnsworth = 0;
    cfg->bandwidth_hz = 150.0f;
    cfg->matched_filter = 0;
    cfg->track = 1;
    cfg->attack = 1;
    cfg->decay = 1;
    cfg->dash2dot = 3.0;
    cfg->risetime_ms = 4.0;
    cfg->edge_shape = 0;
    cfg->pre_ms = 4.0;
    cfg->post_ms = 4.0;
    cfg->qsk_risetime_ms = 4.0;
    cfg->txlevel_db = -3.0f;
    cfg->prosigns = NULL;
    cfg->prosign_display = 0;
    cfg->noise_char = '*';
    cfg->use_som = 0;
    cfg->squelch_open = 1;
    fldi_cw_default_table(&cfg->table);
}

static int valid_config(const fldi_cw_config_t *cfg)
{
    if (cfg->samplerate <= 0.0f)
        return 0;
    if (cfg->center_hz <= 0.0f ||
        cfg->center_hz >= cfg->samplerate / 2.0f)
        return 0;
    if (cfg->wpm < 5.0 || cfg->wpm > 100.0)
        return 0;
    if (cfg->farnsworth_wpm < 5.0 || cfg->farnsworth_wpm > 100.0)
        return 0;
    if (cfg->bandwidth_hz <= 0.0f ||
        cfg->bandwidth_hz > cfg->samplerate / 2.0f)
        return 0;
    if (cfg->attack < 0 || cfg->attack > 2)
        return 0;
    if (cfg->decay < 0 || cfg->decay > 2)
        return 0;
    if (cfg->dash2dot <= 1.0 || cfg->dash2dot > 10.0)
        return 0;
    if (cfg->risetime_ms < 0.0 || cfg->pre_ms < 0.0 ||
        cfg->post_ms < 0.0 || cfg->qsk_risetime_ms < 0.0)
        return 0;
    if (cfg->edge_shape != 0 && cfg->edge_shape != 1)
        return 0;
    if (cfg->prosigns != NULL) {
        int i;

        for (i = 0; i < 9; i++) {
            if (cfg->prosigns[i] == '\0')
                return 0;
        }
    }
    return 1;
}

static void table_init(fldi_cw_t *m, const fldi_cw_config_t *cfg)
{
    int i;

    for (i = 0; i < MORSE_ROWS; i++) {
        int n;

        m->table[i].enabled = morse_table[i].enabled;
        for (n = 0; n < 4 && morse_table[i].chr[n] != '\0'; n++)
            m->table[i].chr[n] = morse_table[i].chr[n];
        m->table[i].chr[n] = '\0';
        m->table[i].prt = morse_table[i].prt;
        m->table[i].rpr = morse_table[i].rpr;
    }
    /* Upstream forces <AA> on; it stays available even though the
     * static table marks it off. */
    for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
        if (!strcmp(m->table[i].chr, "<AA>") ||
            !strcmp(m->table[i].prt, "<AA>"))
            m->table[i].enabled = 1;
    }
    {
        const char *ps = cfg->prosigns;

        if (ps == NULL)
            ps = default_prosigns;
        for (i = 0; i < 9; i++) {
            m->table[i].chr[0] = ps[i];
            m->table[i].chr[1] = '\0';
        }
    }
    {
        static const char accented[][3] = {
            "\xc3\x84", "\xc3\xa4", "\xc3\x86", "\xc3\xa6",
            "\xc3\x85", "\xc3\xa5", "\xc3\x87", "\xc3\xa7",
            "\xc3\x88", "\xc3\xa8", "\xc3\x89", "\xc3\xa9",
            "\xc3\x93", "\xc3\xb3", "\xc3\x96", "\xc3\xb6",
            "\xc3\x98", "\xc3\xb8", "\xc3\x91", "\xc3\xb1",
            "\xc3\x9c", "\xc3\xbc", "\xc3\x9b", "\xc3\xbb"
        };
        int fvals[12];
        int k, n;

        fvals[0] = cfg->table.a_umlaut;
        fvals[1] = cfg->table.a_aelig;
        fvals[2] = cfg->table.a_ring;
        fvals[3] = cfg->table.c_cedilla;
        fvals[4] = cfg->table.e_grave;
        fvals[5] = cfg->table.e_acute;
        fvals[6] = cfg->table.o_acute;
        fvals[7] = cfg->table.o_umlaut;
        fvals[8] = cfg->table.o_slash;
        fvals[9] = cfg->table.n_tilde;
        fvals[10] = cfg->table.u_umlaut;
        fvals[11] = cfg->table.u_circ;
        for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
            for (k = 0; k < 24; k++) {
                if (!strcmp(m->table[i].chr, accented[k]))
                    m->table[i].enabled = 0;
            }
        }
        for (k = 0; k < 12; k++) {
            for (n = 0; n < 2; n++) {
                for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
                    if (!strcmp(m->table[i].chr, accented[2 * k + n]) ||
                        !strcmp(m->table[i].prt, accented[2 * k + n]))
                        m->table[i].enabled = fvals[k] ? 1 : 0;
                }
            }
        }
    }
    {
        static const char *punct[] = {
            "\\", "'", "$", "(", ")", ":", ";", "_", "@", "!"
        };
        int fvals[10];
        int k;

        fvals[0] = cfg->table.backslash;
        fvals[1] = cfg->table.single_quote;
        fvals[2] = cfg->table.dollar_sign;
        fvals[3] = cfg->table.open_paren;
        fvals[4] = cfg->table.close_paren;
        fvals[5] = cfg->table.colon;
        fvals[6] = cfg->table.semi_colon;
        fvals[7] = cfg->table.underscore;
        fvals[8] = cfg->table.at_symbol;
        fvals[9] = cfg->table.exclamation;
        for (k = 0; k < 10; k++) {
            for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
                if (!strcmp(m->table[i].chr, punct[k]) ||
                    !strcmp(m->table[i].prt, punct[k]))
                    m->table[i].enabled = fvals[k] ? 1 : 0;
            }
        }
    }
}

/* Look up a dot-dash string. Returns the display bytes and length,
 * or length 0 when nothing matches. */
static int morse_rx_lookup(fldi_cw_t *m, const char *rx, const char **out)
{
    int i;

    for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
        if (!strcmp(rx, m->table[i].rpr) && m->table[i].enabled) {
            *out = m->prosign_display ? m->table[i].chr : m->table[i].prt;
            return (int)strlen(*out);
        }
    }
    return 0;
}

/* Feed one transmit byte. Returns the dot-dash code for a completed
 * character, or NULL while accumulating or on no match. */
static const char *morse_tx_lookup(fldi_cw_t *m, int c)
{
    int i;

    if (m->utf8_len >= 7)
        m->utf8_len = 0;
    m->utf8[m->utf8_len++] = (char)c;
    m->utf8[m->utf8_len] = '\0';
    if ((unsigned char)m->utf8[0] > 0x7F && m->utf8_len == 1)
        return NULL;
    for (i = 0; m->table[i].rpr[0] != '\0'; i++) {
        if (!strcmp(m->utf8, m->table[i].chr)) {
            m->utf8_len = 0;
            m->utf8[0] = '\0';
            if (!m->table[i].enabled)
                return NULL;
            return m->table[i].rpr;
        }
    }
    m->utf8_len = 0;
    m->utf8[0] = '\0';
    return NULL;
}

static void noise_to_out(fldi_cw_t *m, const char **out, int *len)
{
    if (m->noise_char == '*') {
        *out = "*";
        *len = 1;
    } else if (m->noise_char == '_') {
        *out = "_";
        *len = 1;
    } else if (m->noise_char == ' ') {
        *out = " ";
        *len = 1;
    } else {
        *out = "";
        *len = 0;
    }
}

static int normalize(float *v, int n, int twodots)
{
    int j;
    float max, min, ratio;

    if (n == 0)
        return 0;
    max = v[0];
    min = v[0];
    for (j = 1; j < n; j++) {
        if (v[j] > max)
            max = v[j];
        else if (v[j] < min)
            min = v[j];
    }
    if (max == 0.0f)
        return 0;
    ratio = max > (float)twodots ? 1.0f : 0.33f;
    ratio /= max;
    for (j = 0; j < n; j++)
        v[j] *= ratio;
    return 1;
}

/* Nearest-neighbor decode of the element buffer into display bytes.
 * May yield zero bytes when the noise character is disabled. */
static int som_decode(fldi_cw_t *m, const char **out)
{
    int i, n, winner = -1;
    float diffs;

    if (!normalize(m->cw_buffer, FLDI_CW_WGT_SIZE, (int)m->two_dots)) {
        *out = " ";
        return 1;
    }
    diffs = 999999999999.0f;
    for (i = 0; som_table[i].rpr[0] != '\0'; i++) {
        float difference = 0.0f;

        for (n = 0; n < FLDI_CW_WGT_SIZE; n++) {
            float diff = m->cw_buffer[n] - som_table[i].wgt[n];

            difference += diff * diff;
            if (difference > diffs)
                break;
        }
        if (difference < diffs) {
            winner = i;
            diffs = difference;
        }
    }
    if (som_table[winner].rpr[0] != '\0') {
        int len = morse_rx_lookup(m, som_table[winner].rpr, out);

        if (len == 0)
            noise_to_out(m, out, &len);
        return len;
    }
    {
        int len;

        noise_to_out(m, out, &len);
        return len;
    }
}

static unsigned int usec_diff(unsigned int earlier, unsigned int later)
{
    if (later < earlier)
        return 0;
    return later - earlier;
}

static double decayavg(double average, double input, int weight)
{
    if (weight <= 1)
        return input;
    return ((input - average) / (double)weight) + average;
}

static void sync_parameters(fldi_cw_t *m)
{
    if (m->track)
        m->receive_speed = (int)(m->kwpm / (double)(m->two_dots / 2));
    else
        m->receive_speed = (int)m->wpm;
    m->receive_dot_length = (long)(m->kwpm / (double)m->receive_speed);
    if (m->receive_dot_length <= 0)
        m->receive_dot_length = (long)(m->kwpm / 5.0);
    m->receive_dash_length = 3 * m->receive_dot_length;
    m->noise_threshold = m->receive_dot_length / 2;
}

static void update_tracking(fldi_cw_t *m, long dur_1, long dur_2)
{
    long min_dot = (long)(m->kwpm / 200.0);
    long max_dash = (long)(3.0 * m->kwpm / 5.0);

    if (!m->track)
        return;
    if (dur_1 * 4 < dur_2 || dur_2 * 4 < dur_1)
        return;
    if (dur_1 < min_dot || dur_2 < min_dot)
        return;
    if (dur_2 > max_dash || dur_2 > max_dash)
        return;
    m->two_dots = (long)movavg_run(&m->trackingfilter,
        (double)((dur_1 + dur_2) / 2));
    sync_parameters(m);
}

/* Advance the keying machine. Returns 1 with output set on a
 * decoded event, else 0. */
static int handle_event(fldi_cw_t *m, int event, const char **out, int *len)
{
    *out = "";
    *len = 0;
    switch (event) {
    case EV_KEYDOWN:
        if (m->rxstate == RS_IN_TONE)
            break;
        if (m->rxstate == RS_IDLE) {
            m->smpl_ctr = 0;
            m->rep_len = 0;
            m->cw_ptr = 0;
        }
        m->start = m->smpl_ctr;
        m->rxstate = RS_IN_TONE;
        break;
    case EV_KEYUP: {
        unsigned int element;

        if (m->rxstate != RS_IN_TONE)
            break;
        element = usec_diff(m->start, m->smpl_ctr);

        m->end = m->smpl_ctr;
        sync_parameters(m);
        if (m->noise_threshold > 0 &&
            element < (unsigned int)m->noise_threshold) {
            m->rxstate = RS_IDLE;
            break;
        }
        if (m->last_element != 0) {
            if (element > 2 * m->last_element &&
                element < 4 * m->last_element)
                update_tracking(m, (long)m->last_element,
                    (long)element);
            if (m->last_element > 2 * element &&
                m->last_element < 4 * element)
                update_tracking(m, (long)element,
                    (long)m->last_element);
        }
        m->last_element = element;
        m->rep_buf[m->rep_len++] =
            element <= (unsigned int)m->two_dots ? '.' : '-';
        m->cw_buffer[m->cw_ptr++] = (float)m->last_element;
        if (m->rep_len > FLDI_CW_MAX_ELEMENTS) {
            m->rep_len = 0;
            m->cw_ptr = 0;
            m->rxstate = RS_IDLE;
            m->smpl_ctr = 0;
        } else {
            m->cw_buffer[m->cw_ptr] = 0.0f;
            m->rxstate = RS_AFTER_TONE;
        }
        break;
    }
    case EV_QUERY: {
        unsigned int dot;
        unsigned int silence;

        if (m->rxstate == RS_IN_TONE)
            break;
        sync_parameters(m);
        dot = (unsigned int)m->receive_dot_length;
        silence = usec_diff(m->end, m->smpl_ctr);
        if (silence >= 2 * dot && silence <= 4 * dot &&
            m->rxstate == RS_AFTER_TONE) {
            m->rep_buf[m->rep_len] = '\0';
            *len = morse_rx_lookup(m, m->rep_buf, out);
            if (*len == 0)
                noise_to_out(m, out, len);
            m->rep_len = 0;
            m->rxstate = RS_IDLE;
            m->space_sent = 0;
            m->cw_ptr = 0;
            return 1;
        } else if (silence > 4 * dot && !m->space_sent) {
            *out = " ";
            *len = 1;
            m->space_sent = 1;
            return 1;
        }
        break;
    }
    default:
        break;
    }
    return 0;
}

static int decode_stream(fldi_cw_t *m, double value, char *out, int cap,
    int produced)
{
    int att, dec;
    float norm_noise, norm_sig, diff;
    const char *sc;
    int len;

    switch (m->attack) {
    case 0:
        att = 400;
        break;
    case 1:
    default:
        att = 200;
        break;
    case 2:
        att = 100;
        break;
    }
    switch (m->decay) {
    case 0:
        dec = 2000;
        break;
    case 1:
    default:
        dec = 1000;
        break;
    case 2:
        dec = 500;
        break;
    }
    m->sig_avg = decayavg(m->sig_avg, value, dec);
    if (value < m->sig_avg) {
        if (value < m->noise_floor)
            m->noise_floor = decayavg(m->noise_floor, value, att);
        else
            m->noise_floor = decayavg(m->noise_floor, value, dec);
    }
    if (value > m->sig_avg) {
        if (value > m->agc_peak)
            m->agc_peak = decayavg(m->agc_peak, value, att);
        else
            m->agc_peak = decayavg(m->agc_peak, value, dec);
    }
    norm_noise = (float)(m->noise_floor / m->agc_peak);
    norm_sig = (float)(m->sig_avg / m->agc_peak);
    if (m->agc_peak)
        value /= m->agc_peak;
    else
        value = 0.0;
    diff = norm_sig - norm_noise;
    m->upper = norm_sig - 0.2 * diff;
    m->lower = norm_noise + 0.7 * diff;
    if (m->squelch_open) {
        if (value > m->upper && m->rxstate != RS_IN_TONE)
            handle_event(m, EV_KEYDOWN, &sc, &len);
        if (value < m->lower && m->rxstate == RS_IN_TONE)
            handle_event(m, EV_KEYUP, &sc, &len);
    }
    if (handle_event(m, EV_QUERY, &sc, &len)) {
        int i;

        if (m->use_som) {
            len = som_decode(m, &sc);
            m->cw_ptr = 0;
            memset(m->cw_buffer, 0, sizeof(m->cw_buffer));
        }
        for (i = 0; i < len; i++) {
            if (produced < cap)
                out[produced] = sc[i];
            produced++;
        }
    }
    return produced;
}

int fldi_cw_rx_feed(fldi_cw_t *m, const float *samples, int n,
    char *out, int cap)
{
    int i, produced = 0;

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    for (i = 0; i < n; i++) {
        fldi_complex_f z;
        const fldi_complex_f *zp;
        int n_out, k;

        z.re = samples[i] * (float)cos(m->fft_phase);
        z.im = samples[i] * (float)sin(m->fft_phase);
        m->fft_phase += FLDI_CW_TWOPI * (double)m->center /
            (double)m->samplerate;
        if (m->fft_phase > FLDI_CW_TWOPI)
            m->fft_phase -= FLDI_CW_TWOPI;
        n_out = fldi_fftfilt_run(m->filter, z, &zp);
        for (k = 0; k < n_out; k++) {
            double value;

            m->smpl_ctr++;
            if (m->smpl_ctr % FLDI_CW_DEC_RATIO)
                continue;
            value = (double)fldi_cabs(zp[k]);
            value = movavg_run(&m->bitfilter, value);
            produced = decode_stream(m, value, out, cap, produced);
        }
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_cw_rx_max_chars(const fldi_cw_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / 32 + 16;
}

static void create_edges(fldi_cw_t *m)
{
    int i;

    m->knum = (int)(m->risetime_ms * (double)m->samplerate / 1000.0);
    if (m->knum > m->symbollen)
        m->knum = m->symbollen;
    for (i = 0; i < m->knum; i++) {
        if (m->edge_shape == 1)
            m->keyshape[i] = (float)(0.42 - 0.5 *
                cos(FLDI_CW_PI * (double)i / (double)m->knum) +
                0.08 * cos(FLDI_CW_TWOPI * (double)i /
                (double)m->knum));
        else
            m->keyshape[i] = (float)(0.5 *
                (1.0 - cos(FLDI_CW_PI * (double)i /
                (double)m->knum)));
    }
}

static float tx_nco(fldi_cw_t *m, float freq)
{
    m->nco_phase += FLDI_CW_TWOPI * (double)freq /
        (double)m->samplerate;
    if (m->nco_phase > FLDI_CW_TWOPI)
        m->nco_phase -= FLDI_CW_TWOPI;
    return (float)sin(m->nco_phase);
}

static void emit_block(fldi_cw_t *m, float *block, int len)
{
    int i;
    float mult = powf(10.0f, m->txlevel_db / 20.0f);

    if (mult > FLDI_CW_SIGLIMIT)
        mult = FLDI_CW_SIGLIMIT;
    for (i = 0; i < len; i++) {
        block[i] *= mult;
        if (block[i] < -FLDI_CW_SIGLIMIT)
            block[i] = -FLDI_CW_SIGLIMIT;
        if (block[i] > FLDI_CW_SIGLIMIT)
            block[i] = FLDI_CW_SIGLIMIT;
    }
}

static void send_symbol(fldi_cw_t *m, int keydown, int len, float *out)
{
    int n;

    if (keydown) {
        for (n = 0; n < len; n++) {
            out[n] = tx_nco(m, m->center);
            if (n < m->knum)
                out[n] *= m->keyshape[n];
            if (len - n < m->knum)
                out[n] *= m->keyshape[len - n];
        }
    } else {
        for (n = 0; n < len; n++)
            out[n] = 0.0f;
    }
    emit_block(m, out, len);
}

static int send_ch(fldi_cw_t *m, int c, float *out)
{
    const char *code;
    int n = 0;

    if (c == ' ' || c == '\n') {
        int len = (int)m->twd;

        send_symbol(m, 0, len, out + n);
        return len;
    }
    code = morse_tx_lookup(m, c);
    if (code == NULL)
        return 0;
    if (m->kpre) {
        float first = (float)m->kpre;
        float later = m->kpre < 3.0f * m->tc - (float)m->kpost ?
            (float)m->kpre : 3.0f * m->tc;
        int len = (int)(m->first_char ? first : later);

        send_symbol(m, 0, len, out + n);
        n += len;
    }
    {
        int count = (int)strlen(code);
        int idx;

        for (idx = 0; idx < count; idx++) {
            int keylen = code[idx] == '-' ?
                (int)((m->dash_weight + 1.0f) * (float)m->symbollen) :
                (int)((m->dash_weight - 1.0f) * (float)m->symbollen);
            float gap;
            int gaplen;

            send_symbol(m, 1, keylen, out + n);
            n += keylen;
            if (idx < count - 1)
                gap = m->tc;
            else if (m->kpost + m->kpre < 3.0f * m->tc)
                gap = m->tch - (float)m->kpre;
            else
                gap = m->tch;
            gaplen = (int)gap;
            send_symbol(m, 0, gaplen, out + n);
            n += gaplen;
        }
    }
    return n;
}

static int tx_span_for(const fldi_cw_t *m)
{
    int maxkey = (int)((m->dash_weight + 1.0f) * (float)m->symbollen);

    return m->kpre + 7 * maxkey + 6 * (int)m->tc + (int)m->tch + 1;
}

int fldi_cw_tx_char_span(const fldi_cw_t *m)
{
    if (m == NULL)
        return -1;
    return tx_span_for(m);
}

static void derive_params(fldi_cw_t *m, const fldi_cw_config_t *cfg)
{
    double kfactor = (double)cfg->samplerate / 1000.0;
    float tc = (float)(1200.0 / cfg->wpm);
    float ta = (float)(1200.0 / cfg->wpm);
    float tch = 3.0f * tc;
    float twd = 4.0f * tc;
    double qskrise = cfg->qsk_risetime_ms;

    m->kwpm = (12.0 * (double)cfg->samplerate) / 10.0;
    m->symbollen =
        (int)round((double)cfg->samplerate * 1.2 / cfg->wpm);
    m->send_dot_length = (long)(m->kwpm / cfg->wpm);
    m->send_dash_length = 3 * m->send_dot_length;
    if (cfg->use_farnsworth && cfg->wpm > cfg->farnsworth_wpm) {
        ta = (float)(60000.0 / cfg->farnsworth_wpm -
            37200.0 / cfg->wpm);
        tch = 3.0f * ta / 19.0f;
        twd = 4.0f * ta / 19.0f;
    }
    tc *= (float)kfactor;
    tch *= (float)kfactor;
    twd *= (float)kfactor;
    m->tc = tc;
    m->tch = tch;
    m->twd = twd;
    m->dash_weight = (float)((cfg->dash2dot + 1.0) / (cfg->dash2dot - 1.0));
    m->kpre = (int)((cfg->pre_ms > qskrise ? cfg->pre_ms : qskrise) *
        kfactor);
    m->kpost = (int)((cfg->post_ms > qskrise ? cfg->post_ms : qskrise) *
        kfactor);
}

static void apply_validated(fldi_cw_t *m, const fldi_cw_config_t *cfg,
    int bitlen)
{
    int i;

    m->samplerate = cfg->samplerate;
    m->center = cfg->center_hz;
    m->wpm = cfg->wpm;
    m->farnsworth_wpm = cfg->farnsworth_wpm;
    m->use_farnsworth = cfg->use_farnsworth ? 1 : 0;
    m->bandwidth = cfg->matched_filter ?
        (float)(5.0 * (double)((int)cfg->wpm) / 1.2) : cfg->bandwidth_hz;
    m->matched_filter = cfg->matched_filter ? 1 : 0;
    m->track = cfg->track ? 1 : 0;
    m->attack = cfg->attack;
    m->decay = cfg->decay;
    m->dash2dot = cfg->dash2dot;
    m->risetime_ms = cfg->risetime_ms;
    m->edge_shape = cfg->edge_shape;
    m->pre_ms = cfg->pre_ms;
    m->post_ms = cfg->post_ms;
    m->qsk_risetime_ms = cfg->qsk_risetime_ms;
    m->txlevel_db = cfg->txlevel_db;
    m->prosign_display = cfg->prosign_display ? 1 : 0;
    m->noise_char = cfg->noise_char;
    m->use_som = cfg->use_som ? 1 : 0;
    m->squelch_open = cfg->squelch_open ? 1 : 0;
    derive_params(m, cfg);
    table_init(m, cfg);
    create_edges(m);
    fldi_fftfilt_create_lpf(m->filter, m->bandwidth / m->samplerate);
    movavg_init(&m->bitfilter, m->bit_buf, bitlen);
    movavg_init(&m->trackingfilter, m->tracking_buf,
        FLDI_CW_TRACKING_SIZE);
    m->two_dots = (long)movavg_run(&m->trackingfilter,
        (double)(2 * m->send_dot_length));
    sync_parameters(m);
    m->fft_phase = 0.0;
    m->nco_phase = 0.0;
    m->sig_avg = 0.0;
    m->noise_floor = 1.0;
    m->upper = 0.6;
    m->lower = 0.4;
    m->rep_len = 0;
    for (i = 0; i < 512; i++)
        m->cw_buffer[i] = 0.0f;
    m->space_sent = 1;
    m->last_element = 0;
    m->start = 0;
    m->end = 0;
    m->utf8_len = 0;
    m->utf8[0] = '\0';
    m->first_char = 1;
    fldi_cw_reset_rx(m);
}

int fldi_cw_apply_config(fldi_cw_t *m, const fldi_cw_config_t *cfg)
{
    fldi_fftfilt_t *filter;
    double *bit_buf;
    float *keyshape;
    float *scratch;
    int bitlen, knum, span;

    if (m == NULL || cfg == NULL || !valid_config(cfg))
        return -1;
    bitlen = (int)round((double)cfg->samplerate * 1.2 / cfg->wpm) /
        (2 * FLDI_CW_DEC_RATIO);
    if (bitlen < 1)
        bitlen = 1;
    knum = (int)(cfg->risetime_ms * (double)cfg->samplerate / 1000.0);
    if (knum >
        (int)round((double)cfg->samplerate * 1.2 / cfg->wpm))
        knum = (int)round((double)cfg->samplerate * 1.2 / cfg->wpm);
    {
        /* Worst case: pre-silence plus seven dashes with gaps. */
        float w = (float)((cfg->dash2dot + 1.0) / (cfg->dash2dot - 1.0));
        int sym = (int)round((double)cfg->samplerate * 1.2 / cfg->wpm);
        double kfactor = (double)cfg->samplerate / 1000.0;
        float tc = (float)(1200.0 / cfg->wpm) * (float)kfactor;
        float ta = (float)(1200.0 / cfg->wpm);
        float tch = 3.0f * ta;
        double qskrise = cfg->qsk_risetime_ms;
        int kpre = (int)((cfg->pre_ms > qskrise ? cfg->pre_ms : qskrise) *
            kfactor);

        if (cfg->use_farnsworth && cfg->wpm > cfg->farnsworth_wpm) {
            ta = (float)(60000.0 / cfg->farnsworth_wpm -
                37200.0 / cfg->wpm);
            tch = 3.0f * ta / 19.0f;
        }
        tch *= (float)kfactor;
        span = kpre + 7 * (int)((w + 1.0f) * (float)sym) + 6 * (int)tc +
            (int)tch + 1;
    }
    filter = fldi_fftfilt_alloc(FLDI_CW_FFT_SIZE);
    bit_buf = (double *)malloc((size_t)bitlen * sizeof(*bit_buf));
    keyshape = (float *)malloc(
        (size_t)(knum > 0 ? knum : 1) * sizeof(*keyshape));
    scratch = (float *)malloc((size_t)span * sizeof(*scratch));
    if (filter == NULL || bit_buf == NULL || keyshape == NULL ||
        scratch == NULL) {
        fldi_fftfilt_free(filter);
        free(bit_buf);
        free(keyshape);
        free(scratch);
        return -1;
    }
    fldi_fftfilt_free(m->filter);
    free(m->bit_buf);
    free(m->keyshape);
    free(m->tx_scratch);
    m->filter = filter;
    m->bit_buf = bit_buf;
    m->keyshape = keyshape;
    m->tx_scratch = scratch;
    m->tx_scratch_cap = span;
    apply_validated(m, cfg, bitlen);
    return 0;
}

fldi_cw_t *fldi_cw_alloc(const fldi_cw_config_t *cfg)
{
    fldi_cw_config_t actual;
    fldi_cw_t *m;

    if (cfg == NULL) {
        fldi_cw_default_config(&actual);
        cfg = &actual;
    }
    if (!valid_config(cfg))
        return NULL;
    m = (fldi_cw_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    if (fldi_cw_apply_config(m, cfg) != 0) {
        free(m);
        return NULL;
    }
    return m;
}

void fldi_cw_free(fldi_cw_t *m)
{
    if (m == NULL)
        return;
    fldi_fftfilt_free(m->filter);
    free(m->bit_buf);
    free(m->keyshape);
    free(m->tx_scratch);
    free(m);
}

void fldi_cw_reset_rx(fldi_cw_t *m)
{
    if (m == NULL)
        return;
    m->rxstate = RS_IDLE;
    m->smpl_ctr = 0;
    m->cw_ptr = 0;
    m->agc_peak = 0.0;
}

void fldi_cw_set_squelch_open(fldi_cw_t *m, int open)
{
    if (m == NULL)
        return;
    m->squelch_open = open ? 1 : 0;
}

int fldi_cw_receive_wpm(const fldi_cw_t *m)
{
    return m->receive_speed;
}

void fldi_cw_tx_begin(fldi_cw_t *m)
{
    if (m == NULL)
        return;
    m->nco_phase = 0.0;
    m->first_char = 1;
}

int fldi_cw_tx_putc(fldi_cw_t *m, int c, float *out, int cap)
{
    int n, i, keep;

    if (m == NULL || c < 0 || c > 255 || cap < 0 ||
        (cap > 0 && out == NULL))
        return -1;
    n = send_ch(m, c, m->tx_scratch);
    m->first_char = 0;
    if (n > m->tx_scratch_cap)
        return -1;
    keep = n < cap ? n : cap;
    for (i = 0; i < keep; i++)
        out[i] = m->tx_scratch[i];
    if (n > cap)
        return -2;
    return n;
}

int fldi_cw_tx_end(fldi_cw_t *m)
{
    if (m == NULL)
        return -1;
    m->first_char = 1;
    return 0;
}
