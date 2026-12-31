/* Copyright (c) 1999-2004 Pawel Jalocha, SP9VRC, Dave Freese, W1HKJ,
 * and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MT63 modem ported from FLDigi 4.1.23: src/mt63/mt63.cxx,
 * src/mt63/mt63base.cxx and the MT63 subset of src/mt63/dsp.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <fldigi/mt63.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MT63_RATE 8000
#define MT63_SYMBOL_LEN 512
#define MT63_SYMBOL_SEPAR 200
#define MT63_DATA_CARR_SEPAR 4
#define MT63_DATA_CARRIERS 64
#define MT63_SYNC_TONES 4
#define MT63_SYNC_STEP 50
#define MT63_SYNC_DIV 4
#define MT63_SYNC_AVER_LEN 4
#define MT63_DATA_SCAN_MARGIN 8
#define MT63_TRACK_PIPE_LEN 32
#define MT63_TONE_AMP 0.8
#define MT63_RX_CHUNK 1024

typedef struct {
    double re, im;
} mt63_cmplx;

static const int mt63_short_patt[64] = {
    4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7,
    4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7,
    4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7,
    4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7
};

static const int mt63_long_patt[64] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
    33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
    49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 0
};

static const double mt63_symbol_shape[512] = {
    -0.00000000, +0.00000665, +0.00002657, +0.00005975,
    +0.00010613, +0.00016562, +0.00023810, +0.00032341,
    +0.00042134, +0.00053162, +0.00065389, +0.00078773,
    +0.00093261, +0.00108789, +0.00125283, +0.00142653,
    +0.00160798, +0.00179599, +0.00198926, +0.00218628,
    +0.00238542, +0.00258487, +0.00278264, +0.00297662,
    +0.00316452, +0.00334394, +0.00351232, +0.00366701,
    +0.00380526, +0.00392424, +0.00402109, +0.00409288,
    +0.00413671, +0.00414969, +0.00412898, +0.00407182,
    +0.00397555, +0.00383764, +0.00365574, +0.00342767,
    +0.00315145, +0.00282534, +0.00244787, +0.00201781,
    +0.00153424, +0.00099653, +0.00040435, -0.00024231,
    -0.00094314, -0.00169753, -0.00250453, -0.00336293,
    -0.00427118, -0.00522749, -0.00622977, -0.00727569,
    -0.00836272, -0.00948809, -0.01064886, -0.01184193,
    -0.01306405, -0.01431189, -0.01558198, -0.01687083,
    -0.01817486, -0.01949051, -0.02081416, -0.02214223,
    -0.02347113, -0.02479733, -0.02611728, -0.02742752,
    -0.02872457, -0.03000504, -0.03126551, -0.03250262,
    -0.03371298, -0.03489320, -0.03603988, -0.03714954,
    -0.03821868, -0.03924367, -0.04022079, -0.04114620,
    -0.04201589, -0.04282570, -0.04357126, -0.04424801,
    -0.04485118, -0.04537575, -0.04581648, -0.04616787,
    -0.04642421, -0.04657955, -0.04662769, -0.04656225,
    -0.04637665, -0.04606414, -0.04561786, -0.04503082,
    -0.04429599, -0.04340631, -0.04235475, -0.04113436,
    -0.03973834, -0.03816006, -0.03639316, -0.03443155,
    -0.03226956, -0.02990192, -0.02732385, -0.02453112,
    -0.02152012, -0.01828789, -0.01483216, -0.01115146,
    -0.00724508, -0.00311317, +0.00124328, +0.00582236,
    +0.01062127, +0.01563627, +0.02086273, +0.02629504,
    +0.03192674, +0.03775043, +0.04375787, +0.04993995,
    +0.05628681, +0.06278780, +0.06943159, +0.07620621,
    +0.08309914, +0.09009732, +0.09718730, +0.10435526,
    +0.11158715, +0.11886870, +0.12618560, +0.13352351,
    +0.14086819, +0.14820561, +0.15552198, +0.16280389,
    +0.17003841, +0.17721311, +0.18431620, +0.19133661,
    +0.19826401, +0.20508896, +0.21180289, +0.21839823,
    +0.22486845, +0.23120806, +0.23741270, +0.24347919,
    +0.24940549, +0.25519079, +0.26083547, +0.26634116,
    +0.27171067, +0.27694807, +0.28205857, +0.28704860,
    +0.29192571, +0.29669855, +0.30137684, +0.30597130,
    +0.31049362, +0.31495636, +0.31937292, +0.32375741,
    +0.32812465, +0.33249001, +0.33686936, +0.34127898,
    +0.34573545, +0.35025554, +0.35485613, +0.35955412,
    +0.36436627, +0.36930915, +0.37439902, +0.37965170,
    +0.38508250, +0.39070609, +0.39653642, +0.40258662,
    +0.40886890, +0.41539446, +0.42217341, +0.42921470,
    +0.43652603, +0.44411383, +0.45198311, +0.46013753,
    +0.46857925, +0.47730896, +0.48632585, +0.49562756,
    +0.50521021, +0.51506840, +0.52519520, +0.53558220,
    +0.54621950, +0.55709582, +0.56819849, +0.57951351,
    +0.59102568, +0.60271860, +0.61457478, +0.62657574,
    +0.63870210, +0.65093366, +0.66324951, +0.67562817,
    +0.68804763, +0.70048553, +0.71291922, +0.72532590,
    +0.73768272, +0.74996688, +0.76215572, +0.77422687,
    +0.78615828, +0.79792836, +0.80951602, +0.82090079,
    +0.83206287, +0.84298315, +0.85364335, +0.86402598,
    +0.87411443, +0.88389296, +0.89334677, +0.90246195,
    +0.91122553, +0.91962547, +0.92765062, +0.93529073,
    +0.94253642, +0.94937916, +0.95581122, +0.96182562,
    +0.96741616, +0.97257728, +0.97730410, +0.98159233,
    +0.98543825, +0.98883864, +0.99179079, +0.99429241,
    +0.99634163, +0.99793696, +0.99907728, +0.99976178,
    +0.99999000, +0.99976178, +0.99907728, +0.99793696,
    +0.99634163, +0.99429241, +0.99179079, +0.98883864,
    +0.98543825, +0.98159233, +0.97730410, +0.97257728,
    +0.96741616, +0.96182562, +0.95581122, +0.94937916,
    +0.94253642, +0.93529073, +0.92765062, +0.91962547,
    +0.91122553, +0.90246195, +0.89334677, +0.88389296,
    +0.87411443, +0.86402598, +0.85364335, +0.84298315,
    +0.83206287, +0.82090079, +0.80951602, +0.79792836,
    +0.78615828, +0.77422687, +0.76215572, +0.74996688,
    +0.73768272, +0.72532590, +0.71291922, +0.70048553,
    +0.68804763, +0.67562817, +0.66324951, +0.65093366,
    +0.63870210, +0.62657574, +0.61457478, +0.60271860,
    +0.59102568, +0.57951351, +0.56819849, +0.55709582,
    +0.54621950, +0.53558220, +0.52519520, +0.51506840,
    +0.50521021, +0.49562756, +0.48632585, +0.47730896,
    +0.46857925, +0.46013753, +0.45198311, +0.44411383,
    +0.43652603, +0.42921470, +0.42217341, +0.41539446,
    +0.40886890, +0.40258662, +0.39653642, +0.39070609,
    +0.38508250, +0.37965170, +0.37439902, +0.36930915,
    +0.36436627, +0.35955412, +0.35485613, +0.35025554,
    +0.34573545, +0.34127898, +0.33686936, +0.33249001,
    +0.32812465, +0.32375741, +0.31937292, +0.31495636,
    +0.31049362, +0.30597130, +0.30137684, +0.29669855,
    +0.29192571, +0.28704860, +0.28205857, +0.27694807,
    +0.27171067, +0.26634116, +0.26083547, +0.25519079,
    +0.24940549, +0.24347919, +0.23741270, +0.23120806,
    +0.22486845, +0.21839823, +0.21180289, +0.20508896,
    +0.19826401, +0.19133661, +0.18431620, +0.17721311,
    +0.17003841, +0.16280389, +0.15552198, +0.14820561,
    +0.14086819, +0.13352351, +0.12618560, +0.11886870,
    +0.11158715, +0.10435526, +0.09718730, +0.09009732,
    +0.08309914, +0.07620621, +0.06943159, +0.06278780,
    +0.05628681, +0.04993995, +0.04375787, +0.03775043,
    +0.03192674, +0.02629504, +0.02086273, +0.01563627,
    +0.01062127, +0.00582236, +0.00124328, -0.00311317,
    -0.00724508, -0.01115146, -0.01483216, -0.01828789,
    -0.02152012, -0.02453112, -0.02732385, -0.02990192,
    -0.03226956, -0.03443155, -0.03639316, -0.03816006,
    -0.03973834, -0.04113436, -0.04235475, -0.04340631,
    -0.04429599, -0.04503082, -0.04561786, -0.04606414,
    -0.04637665, -0.04656225, -0.04662769, -0.04657955,
    -0.04642421, -0.04616787, -0.04581648, -0.04537575,
    -0.04485118, -0.04424801, -0.04357126, -0.04282570,
    -0.04201589, -0.04114620, -0.04022079, -0.03924367,
    -0.03821868, -0.03714954, -0.03603988, -0.03489320,
    -0.03371298, -0.03250262, -0.03126551, -0.03000504,
    -0.02872457, -0.02742752, -0.02611728, -0.02479733,
    -0.02347113, -0.02214223, -0.02081416, -0.01949051,
    -0.01817486, -0.01687083, -0.01558198, -0.01431189,
    -0.01306405, -0.01184193, -0.01064886, -0.00948809,
    -0.00836272, -0.00727569, -0.00622977, -0.00522749,
    -0.00427118, -0.00336293, -0.00250453, -0.00169753,
    -0.00094314, -0.00024231, +0.00040435, +0.00099653,
    +0.00153424, +0.00201781, +0.00244787, +0.00282534,
    +0.00315145, +0.00342767, +0.00365574, +0.00383764,
    +0.00397555, +0.00407182, +0.00412898, +0.00414969,
    +0.00413671, +0.00409288, +0.00402109, +0.00392424,
    +0.00380526, +0.00366701, +0.00351232, +0.00334394,
    +0.00316452, +0.00297662, +0.00278264, +0.00258487,
    +0.00238542, +0.00218628, +0.00198926, +0.00179599,
    +0.00160798, +0.00142653, +0.00125283, +0.00108789,
    +0.00093261, +0.00078773, +0.00065389, +0.00053162,
    +0.00042134, +0.00032341, +0.00023810, +0.00016562,
    +0.00010613, +0.00005975, +0.00002657, +0.00000665,
};

typedef struct {
    uint32_t s[31];
    int f, r;
} mt63_rand_t;

static void mt63_rand_init(mt63_rand_t *r)
{
    int i, f, q;

    r->s[0] = 1;
    for (i = 1; i < 31; i++) {
        long hi = (long)r->s[i - 1] / 127773L;
        long lo = (long)r->s[i - 1] % 127773L;
        long test = 16807L * lo - 2836L * hi;

        r->s[i] =
            (uint32_t)(test > 0 ? test : test + 2147483647L);
    }
    f = 3;
    q = 0;
    for (i = 0; i < 310; i++) {
        r->s[f] += r->s[q];
        if (++f == 31)
            f = 0;
        if (++q == 31)
            q = 0;
    }
    r->f = f;
    r->r = q;
}

static int mt63_rand_next(mt63_rand_t *r)
{
    int32_t s;
    int out;

    r->s[r->f] += r->s[r->r];
    s = (int32_t)r->s[r->f];
    out = (int)(s >> 1) & 0x7fffffff;
    if (++r->f == 31)
        r->f = 0;
    if (++r->r == 31)
        r->r = 0;
    return out;
}

static double mt63_power(mt63_cmplx a)
{
    return a.re * a.re + a.im * a.im;
}

static double mt63_find_max_power_pos(const mt63_cmplx *data,
    int len, int *pos)
{
    double max = mt63_power(data[0]);
    double pwr;
    int i, p = 0;

    for (i = 1; i < len; i++) {
        pwr = mt63_power(data[i]);
        if (pwr > max) {
            max = pwr;
            p = i;
        }
    }
    *pos = p;
    return max;
}

static double mt63_find_max_pos(const double *data, int len,
    int *pos)
{
    double max = data[0];
    int i, p = 0;

    for (i = 1; i < len; i++) {
        if (data[i] > max) {
            max = data[i];
            p = i;
        }
    }
    *pos = p;
    return max;
}

static double mt63_blackman3(double phase)
{
    return 0.35875 + 0.48829 * cos(phase) +
        0.14128 * cos(2 * phase) + 0.01168 * cos(3 * phase);
}

static void mt63_win_fir_i(double low, double upp, double *shape,
    int len)
{
    int i;

    for (i = 0; i < len; i++) {
        double time = i + 1.0 - (double)len / 2;
        double phase = 2 * M_PI * time / len;
        double s;

        if (time == 0)
            s = upp - low;
        else
            s = (sin(upp * time) - sin(low * time)) / time;
        shape[i] = s * mt63_blackman3(phase) / M_PI;
    }
}

static void mt63_win_fir_q(double low, double upp, double *shape,
    int len)
{
    int i;

    for (i = 0; i < len; i++) {
        double time = i + 1.0 - (double)len / 2;
        double phase = 2 * M_PI * time / len;
        double s;

        if (time == 0)
            s = 0.0;
        else
            s = (-cos(upp * time) + cos(low * time)) / time;
        shape[i] = (-s) * mt63_blackman3(phase) / M_PI;
    }
}

static void mt63_walsh_trans(double *data, int len)
{
    int step, ptr, ptr2;

    for (step = 1; step < len; step *= 2) {
        for (ptr = 0; ptr < len; ptr += 2 * step) {
            for (ptr2 = ptr; (ptr2 - ptr) < step; ptr2++) {
                double bit1 = data[ptr2];
                double bit2 = data[ptr2 + step];

                data[ptr2] = bit1 + bit2;
                data[ptr2 + step] = bit2 - bit1;
            }
        }
    }
}

static void mt63_walsh_inv(double *data, int len)
{
    int step, ptr, ptr2;

    for (step = len / 2; step; step /= 2) {
        for (ptr = 0; ptr < len; ptr += 2 * step) {
            for (ptr2 = ptr; (ptr2 - ptr) < step; ptr2++) {
                double bit1 = data[ptr2];
                double bit2 = data[ptr2 + step];

                data[ptr2] = bit1 - bit2;
                data[ptr2 + step] = bit1 + bit2;
            }
        }
    }
}

typedef struct {
    int brevid[512];
    mt63_cmplx twid[512];
} mt63_fft_t;

static void mt63_fft_preset(mt63_fft_t *f)
{
    int i;

    for (i = 0; i < 512; i++) {
        double phi = (2 * M_PI * i) / 512;

        f->twid[i].re = cos(phi);
        f->twid[i].im = sin(phi);
    }
    for (i = 0; i < 512; i++) {
        int ridx = 0;
        int mask, rmask;

        for (mask = 512 / 2, rmask = 1; mask;
            mask >>= 1, rmask <<= 1) {
            if (i & mask)
                ridx |= rmask;
        }
        f->brevid[i] = ridx;
    }
}

static void mt63_fft_bf(mt63_cmplx *a, mt63_cmplx *b,
    mt63_cmplx w)
{
    mt63_cmplx tmp;

    tmp.re = b->re * w.re + b->im * w.im;
    tmp.im = -b->re * w.im + b->im * w.re;
    b->re = a->re - tmp.re;
    b->im = a->im - tmp.im;
    a->re = a->re + tmp.re;
    a->im = a->im + tmp.im;
}

static void mt63_fft_2(mt63_cmplx *a, mt63_cmplx *b)
{
    mt63_cmplx tmp;

    tmp.re = b->re;
    tmp.im = b->im;
    b->re = a->re - b->re;
    b->im = a->im - b->im;
    a->re += tmp.re;
    a->im += tmp.im;
}

static void mt63_fft_core(mt63_fft_t *f, mt63_cmplx *data)
{
    int groups, half, group, bf, tidx;
    int halfsize = 512 / 2;

    for (bf = 0; bf < 512; bf += 2)
        mt63_fft_2(data + bf, data + bf + 1);
    for (groups = halfsize / 2, half = 2; groups;
        groups >>= 1, half <<= 1) {
        for (group = 0, bf = 0; group < groups;
            group++, bf += half) {
            for (tidx = 0; tidx < halfsize;
                tidx += groups, bf++) {
                mt63_fft_bf(data + bf, data + bf + half,
                    f->twid[tidx]);
            }
        }
    }
}

static void mt63_lowpass2_coeff(double integ, double *w1,
    double *w2, double *w5)
{
    *w1 = 1.0 / integ;
    *w2 = 2.0 / integ;
    *w5 = 5.0 / integ;
}

static void mt63_lowpass2_d(double in, double *mid, double *out,
    double w1, double w2, double w5)
{
    double sum = *mid + *out;
    double diff = *mid - *out;

    *mid += w2 * in - w1 * sum;
    *out += w5 * diff;
}

static void mt63_lowpass2_c(mt63_cmplx in, mt63_cmplx *mid,
    mt63_cmplx *out, double w1, double w2, double w5)
{
    double sum_re = mid->re + out->re;
    double sum_im = mid->im + out->im;
    double diff_re = mid->re - out->re;
    double diff_im = mid->im - out->im;

    mid->re += w2 * in.re - w1 * sum_re;
    mid->im += w2 * in.im - w1 * sum_im;
    out->re += w5 * diff_re;
    out->im += w5 * diff_im;
}

static double mt63_find_min_pos(const double *data, int len,
    int *pos)
{
    double min = data[0];
    int i, p = 0;

    for (i = 1; i < len; i++) {
        if (data[i] < min) {
            min = data[i];
            p = i;
        }
    }
    *pos = p;
    return min;
}

static double mt63_rms(const double *data, int len)
{
    double sum = 0.0;
    int i;

    for (i = 0; i < len; i++)
        sum += data[i] * data[i];
    return sqrt(sum / len);
}

typedef struct {
    double tap[128 + 8 + MT63_RX_CHUNK];
    double shape_i[128];
    double shape_q[128];
    int tap_len;
    int len;
    int rate;
} mt63_split_t;

static void mt63_split_preset(mt63_split_t *s, int len, int rate,
    double low, double upp)
{
    int i;

    s->len = len;
    s->rate = rate;
    s->tap_len = len;
    mt63_win_fir_i(low, upp, s->shape_i, len);
    mt63_win_fir_q(low, upp, s->shape_q, len);
    for (i = 0; i < len; i++)
        s->tap[i] = 0.0;
}

static int mt63_split_process(mt63_split_t *s, const double *in,
    int inlen, mt63_cmplx *out)
{
    int i, o = 0, l;

    for (i = 0; i < inlen; i++)
        s->tap[s->tap_len + i] = in[i];
    s->tap_len += inlen;
    l = s->tap_len - s->len;
    for (i = 0; i < l; i += s->rate) {
        double sum_i = 0.0;
        double sum_q = 0.0;
        int t, k;

        for (k = i, t = 0; t < s->len; t++, k++) {
            sum_i += s->tap[k] * s->shape_i[t];
            sum_q += s->tap[k] * s->shape_q[t];
        }
        out[o].re = sum_i;
        out[o].im = sum_q;
        o++;
    }
    s->tap_len -= i;
    for (l = 0; l < s->tap_len; l++)
        s->tap[l] = s->tap[i + l];
    return o;
}

typedef struct {
    double tap[128];
    double shape_i[128];
    double shape_q[128];
    int tap_ptr;
    int len;
    int rate;
} mt63_comb_t;

static void mt63_comb_preset(mt63_comb_t *c, int len, int rate,
    double low, double upp)
{
    int i;

    c->len = len;
    c->rate = rate;
    c->tap_ptr = 0;
    mt63_win_fir_i(low, upp, c->shape_i, len);
    mt63_win_fir_q(low, upp, c->shape_q, len);
    for (i = 0; i < len; i++)
        c->tap[i] = 0.0;
}

static int mt63_comb_process(mt63_comb_t *c,
    const mt63_cmplx *in, int inlen, double *out)
{
    int i, o = 0;

    for (i = 0; i < inlen; i++) {
        double iv = in[i].re;
        double qv = in[i].im;
        int r, t, len;

        for (r = 0, t = c->tap_ptr; t < c->len; t++, r++)
            c->tap[t] +=
                iv * c->shape_i[r] + qv * c->shape_q[r];
        for (t = 0; t < c->tap_ptr; t++, r++)
            c->tap[t] +=
                iv * c->shape_i[r] + qv * c->shape_q[r];
        len = c->len - c->tap_ptr;
        if (len < c->rate) {
            for (r = 0; r < len; r++) {
                out[o++] = c->tap[c->tap_ptr];
                c->tap[c->tap_ptr++] = 0.0;
            }
            c->tap_ptr = 0;
            for (; r < c->rate; r++) {
                out[o++] = c->tap[c->tap_ptr];
                c->tap[c->tap_ptr++] = 0.0;
            }
        } else {
            for (r = 0; r < c->rate; r++) {
                out[o++] = c->tap[c->tap_ptr];
                c->tap[c->tap_ptr++] = 0.0;
            }
        }
    }
    return o;
}

typedef struct {
    mt63_cmplx buff[512];
    int len;
    int dist;
} mt63_overlap_t;

static void mt63_overlap_preset(mt63_overlap_t *w, int len,
    int dist)
{
    int i;

    w->len = len;
    w->dist = dist;
    for (i = 0; i < len; i++) {
        w->buff[i].re = 0.0;
        w->buff[i].im = 0.0;
    }
}

static void mt63_overlap_process(mt63_overlap_t *w,
    const mt63_cmplx *in, int inlen, mt63_cmplx *out)
{
    int slides = inlen / w->len;
    int s, o = 0;

    for (s = 0; s < slides; s++) {
        const mt63_cmplx *inp = in + s * w->len;
        int i;

        for (i = 0; i < w->dist; i++) {
            out[o].re = w->buff[i].re +
                inp[i].re * mt63_symbol_shape[i];
            out[o].im = w->buff[i].im +
                inp[i].im * mt63_symbol_shape[i];
            o++;
        }
        for (; i < w->len - w->dist; i++) {
            w->buff[i - w->dist].re = w->buff[i].re +
                inp[i].re * mt63_symbol_shape[i];
            w->buff[i - w->dist].im = w->buff[i].im +
                inp[i].im * mt63_symbol_shape[i];
        }
        for (; i < w->len; i++) {
            w->buff[i - w->dist].re =
                inp[i].re * mt63_symbol_shape[i];
            w->buff[i - w->dist].im =
                inp[i].im * mt63_symbol_shape[i];
        }
    }
}

#define MT63_MAX_INTEG 32
#define MT63_MAX_dspDELAY \
    (MT63_MAX_INTEG * MT63_SYMBOL_SEPAR + 512 + 200)
#define MT63_SCAN_LEN ((64 + 16) * 4)
#define MT63_FIT_LEN (2 * 8 * 4)
#define MT63_DATA_SCAN_LEN (64 + 16)
#define MT63_DEC_SCAN_LEN (2 * 8 + 1)
#define MT63_MAX_DEC_PIPE (16 * MT63_DEC_SCAN_LEN)
#define MT63_MAX_INTLV_PIPE (65 * MT63_DATA_SCAN_LEN)

typedef struct {
    int intlv_len;
    int intlv_size;
    int ptr;
    int patt_ofs[64];
    int pipe[64 * 64];
    int out[64];
} mt63_encoder_t;

typedef struct {
    int scan_len;
    int scan_size;
    int decode_len;
    int decode_size;
    int decode_ptr;
    int intlv_len;
    int intlv_size;
    int intlv_ptr;
    int patt_ofs[64];
    double pipe[MT63_MAX_INTLV_PIPE];
    double walsh[64];
    double snr_mid[MT63_DEC_SCAN_LEN];
    double snr_out[MT63_DEC_SCAN_LEN];
    int decode_pipe[MT63_MAX_DEC_PIPE];
    double w1, w2, w5;
    int output;
    double snr;
    int carr_ofs;
} mt63_decoder_t;

typedef struct {
    int first_carr;
    int alias_len;
    int rate;
    int interleave;
    const int *patt;
    int tx_vect[64];
    int phase_corr[64];
    double tx_ampl;
    mt63_cmplx win_buff[1024];
    mt63_encoder_t enc;
    mt63_fft_t fft;
    mt63_overlap_t window;
    mt63_comb_t comb;
    double comb_out[200 * 8];
    int comb_len;
    mt63_rand_t rand;
    double maxval;
    int begun;
} mt63_tx_t;

typedef struct {
    int integ_len;
    int first_carr;
    int alias_len;
    int rate;
    int interleave;
    const int *patt;
    int proc_dspdelay;
    int scan_first;
    int fit_len;
    int sync_proc_ptr;
    int sync_ptr;
    int symb_ptr;
    int track_ptr;
    int symb_fit_pos;
    int sync_locked;
    double sync_conf;
    double sync_fofs;
    double sync_fdev;
    double sync_shift;
    double hold_thres;
    double lock_thres;
    int data_proc_ptr;
    int data_scan_first;
    int data_pipe_len;
    int data_pipe_ptr;
    double w1, w2, w5;
    double w1p, w2p, w5p;
    double dw1, dw2, dw5;
    mt63_cmplx line[2 * MT63_MAX_dspDELAY];
    int line_len;
    mt63_cmplx sync_pipe[4][MT63_SCAN_LEN];
    mt63_cmplx sync_phcorr[MT63_SCAN_LEN];
    mt63_cmplx correl_mid[4][MT63_SCAN_LEN];
    mt63_cmplx correl_out[4][MT63_SCAN_LEN];
    double power_mid[MT63_SCAN_LEN];
    double power_out[MT63_SCAN_LEN];
    mt63_cmplx correl_norm[4][MT63_SCAN_LEN];
    mt63_cmplx correl_aver[4][MT63_FIT_LEN];
    mt63_cmplx symb_fit[MT63_FIT_LEN];
    mt63_cmplx symb_pipe[MT63_MAX_INTEG];
    double freq_pipe[MT63_MAX_INTEG];
    mt63_cmplx aver_symb;
    double aver_freq;
    mt63_cmplx ref_slice[MT63_DATA_SCAN_LEN];
    mt63_cmplx data_pipe[16][MT63_DATA_SCAN_LEN];
    double data_pwr_mid[MT63_DATA_SCAN_LEN];
    double data_pwr_out[MT63_DATA_SCAN_LEN];
    mt63_cmplx data_vect[MT63_DATA_SCAN_LEN];
    double data_phase[MT63_DATA_SCAN_LEN];
    mt63_cmplx fft_buff[512];
    mt63_cmplx fft_buff2[512];
    mt63_split_t split;
    mt63_cmplx split_out[MT63_RX_CHUNK / 2 + 2];
    mt63_fft_t fft;
    mt63_decoder_t dec;
    double snr;
    int escape;
    int flushbuffer;
} mt63_rx_t;

struct fldi_mt63 {
    fldi_mt63_config_t cfg;
    double txlevel;
    int bandwidth;
    mt63_tx_t tx;
    mt63_rx_t rx;
};

static void mt63_enc_preset(mt63_encoder_t *e, int intlv,
    const int *patt, mt63_rand_t *rand)
{
    int i, p;

    e->intlv_len = intlv;
    e->intlv_size = intlv * 64;
    for (i = 0; i < e->intlv_size; i++)
        e->pipe[i] = mt63_rand_next(rand) & 1;
    e->ptr = 0;
    for (p = 0, i = 0; i < 64; i++) {
        e->patt_ofs[i] = p * 64;
        p += patt[i];
        if (p >= intlv)
            p -= intlv;
    }
}

static void mt63_enc_process(mt63_encoder_t *e, int code)
{
    double walsh[64];
    int i, k;

    code = (int)(int8_t)code & 127;
    for (i = 0; i < 64; i++)
        walsh[i] = 0;
    if (code < 64)
        walsh[code] = 1.0;
    else
        walsh[code - 64] = -1.0;
    mt63_walsh_inv(walsh, 64);
    for (i = 0; i < 64; i++)
        e->pipe[e->ptr + i] = walsh[i] < 0.0;
    for (i = 0; i < 64; i++) {
        k = e->ptr + e->patt_ofs[i];
        if (k >= e->intlv_size)
            k -= e->intlv_size;
        e->out[i] = e->pipe[k + i];
    }
    e->ptr += 64;
    if (e->ptr >= e->intlv_size)
        e->ptr -= e->intlv_size;
}

/* Walsh decoder: de-interleave each carrier-offset scan, decode,
 * track per-offset SNR, print the best alignment after delay. */
static void mt63_dec_preset(mt63_decoder_t *d, int intlv,
    const int *patt, int margin, int integ)
{
    int i, p;

    d->scan_len = 2 * margin + 1;
    d->scan_size = 64 + 2 * margin;
    mt63_lowpass2_coeff(integ, &d->w1, &d->w2, &d->w5);
    d->decode_len = integ / 2;
    d->decode_size = d->decode_len * d->scan_len;
    for (i = 0; i < d->decode_size; i++)
        d->decode_pipe[i] = 0;
    d->decode_ptr = 0;
    d->intlv_len = intlv;
    for (p = 0, i = 0; i < 64; i++) {
        d->patt_ofs[i] = p * d->scan_size;
        p += patt[i];
        if (p >= intlv)
            p -= intlv;
    }
    d->intlv_size = (intlv + 1) * d->scan_size;
    for (i = 0; i < d->intlv_size; i++)
        d->pipe[i] = 0.0;
    d->intlv_ptr = 0;
    for (i = 0; i < d->scan_len; i++) {
        d->snr_mid[i] = 0.0;
        d->snr_out[i] = 0.0;
    }
    d->snr = 0.0;
    d->carr_ofs = 0;
}

static void mt63_dec_process(mt63_decoder_t *d,
    const double *data)
{
    int s, i, k;
    double min, max, sig, noise, snr;
    int min_pos, max_pos, code;

    for (i = 0; i < d->scan_size; i++)
        d->pipe[d->intlv_ptr + i] = data[i];
    for (s = 0; s < d->scan_len; s++) {
        for (i = 0; i < 64; i++) {
            k = d->intlv_ptr - d->scan_size -
                d->patt_ofs[i];
            if (k < 0)
                k += d->intlv_size;
            if ((s & 1) && (i & 1)) {
                k += d->scan_size;
                if (k >= d->intlv_size)
                    k -= d->intlv_size;
            }
            d->walsh[i] = d->pipe[k + s + i];
        }
        mt63_walsh_trans(d->walsh, 64);
        min = mt63_find_min_pos(d->walsh, 64, &min_pos);
        max = mt63_find_max_pos(d->walsh, 64, &max_pos);
        if (fabs(max) > fabs(min)) {
            code = max_pos + 64;
            sig = fabs(max);
            d->walsh[max_pos] = 0.0;
        } else {
            code = min_pos;
            sig = fabs(min);
            d->walsh[min_pos] = 0.0;
        }
        noise = mt63_rms(d->walsh, 64);
        if (noise > 0.0)
            snr = sig / noise;
        else
            snr = 0.0;
        mt63_lowpass2_d(snr, &d->snr_mid[s], &d->snr_out[s],
            d->w1, d->w2, d->w5);
        d->decode_pipe[d->decode_ptr + s] = code;
    }
    d->intlv_ptr += d->scan_size;
    if (d->intlv_ptr >= d->intlv_size)
        d->intlv_ptr = 0;
    d->decode_ptr += d->scan_len;
    if (d->decode_ptr >= d->decode_size)
        d->decode_ptr = 0;
    max = mt63_find_max_pos(d->snr_out, d->scan_len, &max_pos);
    d->output = d->decode_pipe[d->decode_ptr + max_pos];
    d->snr = max;
    d->carr_ofs = max_pos - (d->scan_len - 1) / 2;
}

/* Transmitter: prefill dither, per-character walsh/interleave/diffphase
 * symbols, overlapped IFFT blocks combined back to real audio. */
static void mt63_tx_preset(mt63_tx_t *t, double freq, int bw,
    int long_il)
{
    double hbw = 1.5 * bw / 2;
    double low = freq - hbw;
    double upp = freq + hbw;
    int step, incr, p, i;

    if (low < 100)
        low = 100;
    if (upp > 4000)
        upp = 4000;
    low *= M_PI / 4000;
    upp *= M_PI / 4000;
    if (bw == 500) {
        t->first_carr =
            (int)floor((freq - bw / 2.0) * 256 / 500 + 0.5);
        t->alias_len = 128;
        t->rate = 8;
    } else if (bw == 1000) {
        t->first_carr =
            (int)floor((freq - bw / 2.0) * 128 / 500 + 0.5);
        t->alias_len = 64;
        t->rate = 4;
    } else {
        t->first_carr =
            (int)floor((freq - bw / 2.0) * 64 / 500 + 0.5);
        t->alias_len = 64;
        t->rate = 2;
    }
    t->tx_ampl = 4.0 / 64;
    if (long_il) {
        t->interleave = 64;
        t->patt = mt63_long_patt;
    } else {
        t->interleave = 32;
        t->patt = mt63_short_patt;
    }
    for (step = 0, incr = 1, p = 0, i = 0; i < 64; i++) {
        t->tx_vect[i] = p;
        step += incr;
        p += step;
    }
    incr = (200 * 4) & 511;
    for (p = (200 * t->first_carr) & 511, i = 0; i < 64;
        i++) {
        t->phase_corr[i] = p;
        p = (p + incr) & 511;
    }
    mt63_enc_preset(&t->enc, t->interleave, t->patt, &t->rand);
    mt63_fft_preset(&t->fft);
    mt63_overlap_preset(&t->window, 512, 200 / 2);
    mt63_comb_preset(&t->comb, t->alias_len, t->rate, low,
        upp);
    t->comb_len = 0;
}

static void mt63_tx_process_vect(mt63_tx_t *t)
{
    int i, c, r;
    mt63_cmplx win_out[200];

    for (i = 0; i < 2 * 512; i++) {
        t->win_buff[i].re = 0.0;
        t->win_buff[i].im = 0.0;
    }
    for (i = 0, c = t->first_carr; i < 64;
        i++, c += 4) {
        r = t->fft.brevid[c & 511] + 512 * (i & 1);
        t->win_buff[r].re =
            t->tx_ampl * t->fft.twid[t->tx_vect[i]].re;
        t->win_buff[r].im =
            -t->tx_ampl * t->fft.twid[t->tx_vect[i]].im;
    }
    mt63_fft_core(&t->fft, t->win_buff);
    mt63_fft_core(&t->fft, t->win_buff + 512);
    for (i = 0; i < 2 * 512; i++)
        t->win_buff[i].im *= -1.0;
    mt63_overlap_process(&t->window, t->win_buff, 2 * 512,
        win_out);
    t->comb_len = mt63_comb_process(&t->comb, win_out, 200,
        t->comb_out);
}

static void mt63_tx_send_char(mt63_tx_t *t, int ch)
{
    int i;

    mt63_enc_process(&t->enc, ch);
    for (i = 0; i < 64; i++) {
        if (t->enc.out[i])
            t->tx_vect[i] =
                (t->tx_vect[i] + t->phase_corr[i]) & 511;
        else
            t->tx_vect[i] = (t->tx_vect[i] +
                t->phase_corr[i] + 512 / 2) & 511;
    }
    mt63_tx_process_vect(t);
}

static void mt63_tx_send_jam(mt63_tx_t *t)
{
    int i, j;
    int left = 512 / 4;
    int right = 3 * (512 / 4);

    for (i = 0; i < 64; i++) {
        j = i & 511;
        if (mt63_rand_next(&t->rand) & 0x100)
            t->tx_vect[j] =
                (t->tx_vect[j] + t->phase_corr[j] + left) &
                511;
        else
            t->tx_vect[j] =
                (t->tx_vect[j] + t->phase_corr[j] + right) &
                511;
    }
    mt63_tx_process_vect(t);
}

/* Receiver: quadrature split/decimate into a delay line, integrated
 * sync correlators, then reference-phase data demodulation. */
static void mt63_rx_preset(mt63_rx_t *r, double freq, int bw,
    int long_il, int integ)
{
    double hbw = 1.5 * bw / 2;
    double low = freq - hbw;
    double upp = freq + hbw;
    int s, i, c;

    if (low < 100)
        low = 100;
    if (upp > 4000)
        upp = 4000;
    low *= M_PI / 4000;
    upp *= M_PI / 4000;
    if (bw == 500) {
        r->first_carr =
            (int)floor((freq - bw / 2.0) * 256 / 500 + 0.5);
        r->alias_len = 128;
        r->rate = 8;
    } else if (bw == 1000) {
        r->first_carr =
            (int)floor((freq - bw / 2.0) * 128 / 500 + 0.5);
        r->alias_len = 64;
        r->rate = 4;
    } else {
        r->first_carr =
            (int)floor((freq - bw / 2.0) * 64 / 500 + 0.5);
        r->alias_len = 64;
        r->rate = 2;
    }
    r->integ_len = integ;
    r->proc_dspdelay = integ * 200;
    if (long_il) {
        r->interleave = 64;
        r->patt = mt63_long_patt;
    } else {
        r->interleave = 32;
        r->patt = mt63_short_patt;
    }
    mt63_fft_preset(&r->fft);
    mt63_split_preset(&r->split, r->alias_len, r->rate, low,
        upp);
    {
        int dspdelay = r->proc_dspdelay + 512 + 200;
        int size = 2 * dspdelay;

        for (i = 0; i < size; i++) {
            r->line[i].re = 0.0;
            r->line[i].im = 0.0;
        }
        r->line_len = dspdelay;
    }
    r->sync_proc_ptr = 0;
    r->scan_first = r->first_carr - 8 * 4;
    if (r->scan_first < 0)
        r->scan_first += 512;
    for (s = 0; s < 4; s++) {
        for (i = 0; i < MT63_SCAN_LEN; i++) {
            r->sync_pipe[s][i].re = 0.0;
            r->sync_pipe[s][i].im = 0.0;
        }
    }
    r->sync_ptr = 0;
    c = (r->scan_first * 200) & 511;
    for (i = 0; i < MT63_SCAN_LEN; i++) {
        r->sync_phcorr[i].re =
            r->fft.twid[c].re * r->fft.twid[c].re -
            r->fft.twid[c].im * r->fft.twid[c].im;
        r->sync_phcorr[i].im =
            2 * r->fft.twid[c].re * r->fft.twid[c].im;
        c = (c + 200) & 511;
    }
    for (s = 0; s < 4; s++) {
        for (i = 0; i < MT63_SCAN_LEN; i++) {
            r->correl_mid[s][i].re = 0.0;
            r->correl_mid[s][i].im = 0.0;
            r->correl_out[s][i].re = 0.0;
            r->correl_out[s][i].im = 0.0;
            r->correl_norm[s][i].re = 0.0;
            r->correl_norm[s][i].im = 0.0;
        }
    }
    mt63_lowpass2_coeff(integ, &r->w1, &r->w2, &r->w5);
    for (i = 0; i < MT63_SCAN_LEN; i++) {
        r->power_mid[i] = 0.0;
        r->power_out[i] = 0.0;
    }
    mt63_lowpass2_coeff(integ * 4, &r->w1p, &r->w2p, &r->w5p);
    r->fit_len = 2 * 8 * 4;
    for (s = 0; s < 4; s++) {
        for (i = 0; i < MT63_FIT_LEN; i++) {
            r->correl_aver[s][i].re = 0.0;
            r->correl_aver[s][i].im = 0.0;
            r->symb_fit[i].re = 0.0;
            r->symb_fit[i].im = 0.0;
        }
    }
    for (i = 0; i < integ; i++) {
        r->symb_pipe[i].re = 0.0;
        r->symb_pipe[i].im = 0.0;
        r->freq_pipe[i] = 0.0;
    }
    r->track_ptr = 0;
    r->symb_fit_pos = 8 * 4;
    r->sync_locked = 0;
    r->sync_conf = 0.0;
    r->sync_fofs = 0.0;
    r->sync_fdev = 0.0;
    r->symb_ptr = 0;
    r->sync_shift = 0.0;
    r->hold_thres = 1.5 * sqrt(1.0 / (integ * 64));
    r->lock_thres = 1.5 * r->hold_thres;
    r->data_proc_ptr = -r->proc_dspdelay;
    r->data_scan_first = r->first_carr - 8 * 4;
    for (i = 0; i < MT63_DATA_SCAN_LEN; i++) {
        r->ref_slice[i].re = 0.0;
        r->ref_slice[i].im = 0.0;
    }
    r->data_pipe_len = integ / 2;
    mt63_lowpass2_coeff(integ, &r->dw1, &r->dw2, &r->dw5);
    for (s = 0; s < r->data_pipe_len; s++) {
        for (i = 0; i < MT63_DATA_SCAN_LEN; i++) {
            r->data_pipe[s][i].re = 0.0;
            r->data_pipe[s][i].im = 0.0;
        }
    }
    r->data_pipe_ptr = 0;
    for (i = 0; i < MT63_DATA_SCAN_LEN; i++) {
        r->data_pwr_mid[i] = 0.0;
        r->data_pwr_out[i] = 0.0;
        r->data_vect[i].re = 0.0;
        r->data_vect[i].im = 0.0;
        r->data_phase[i] = 0.0;
    }
    mt63_dec_preset(&r->dec, r->interleave, r->patt, 8,
        integ);
    r->snr = 0.0;
    r->escape = 0;
    r->aver_symb.re = 0.0;
    r->aver_symb.im = 0.0;
    r->aver_freq = 0.0;
}

static double mt63_ampl(mt63_cmplx a)
{
    return sqrt(a.re * a.re + a.im * a.im);
}

static double mt63_scal_prod(mt63_cmplx a, mt63_cmplx b)
{
    return a.re * b.re + a.im * b.im;
}

static double mt63_scal_prod2(double ia, double qa,
    mt63_cmplx b)
{
    return ia * b.re + qa * b.im;
}

static int mt63_sel_fit_aver_d(const double *data, int len,
    double thres, int loops, double *aver, double *rms,
    int *sel)
{
    int i, loop, incl;
    double sum, errsum, lev, dlev, diff, th;

    for (errsum = sum = 0.0, i = 0; i < len; i++) {
        sum += data[i];
        errsum += data[i] * data[i];
    }
    lev = sum / len;
    errsum /= len;
    errsum -= lev * lev;
    incl = 0;
    for (loop = 0; loop < loops; loop++) {
        th = thres * thres * errsum;
        for (errsum = sum = 0.0, incl = 0, i = 0; i < len;
            i++) {
            diff = (data[i] - lev) * (data[i] - lev);
            if (diff <= th) {
                sum += data[i];
                errsum += diff;
                incl += 1;
            }
        }
        sum /= incl;
        dlev = sum - lev;
        errsum /= incl;
        errsum -= dlev * dlev;
        lev += dlev;
        errsum = fabs(errsum);
    }
    *aver = lev;
    *rms = sqrt(errsum);
    *sel = incl;
    return loop;
}

static int mt63_sel_fit_aver_c(const mt63_cmplx *data, int len,
    double thres, int loops, mt63_cmplx *aver, double *rms,
    int *sel)
{
    int i, loop, incl;
    mt63_cmplx sum, lev, dlev;
    double errsum, diff, th;

    for (errsum = 0.0, sum.re = sum.im = 0.0, i = 0;
        i < len; i++) {
        sum.re += data[i].re;
        sum.im += data[i].im;
        errsum += mt63_power(data[i]);
    }
    lev.re = sum.re / len;
    lev.im = sum.im / len;
    errsum /= len;
    errsum -= mt63_power(lev);
    incl = 0;
    for (loop = 0; loop < loops; loop++) {
        th = 0.5 * thres * thres * errsum;
        for (errsum = 0.0, sum.re = sum.im = 0.0, incl = 0,
            i = 0; i < len; i++) {
            diff = (data[i].re - lev.re) *
                (data[i].re - lev.re) +
                (data[i].im - lev.im) * (data[i].im - lev.im);
            if (diff <= th) {
                sum.re += data[i].re;
                sum.im += data[i].im;
                errsum += diff;
                incl += 1;
            }
        }
        sum.re /= incl;
        sum.im /= incl;
        dlev.re = sum.re - lev.re;
        dlev.im = sum.im - lev.im;
        errsum /= incl;
        errsum -= mt63_power(dlev);
        errsum = fabs(errsum);
        lev.re += dlev.re;
        lev.im += dlev.im;
    }
    *aver = lev;
    *rms = sqrt(errsum);
    *sel = incl;
    return loop;
}

static void mt63_correl_sum(const mt63_cmplx *c1,
    const mt63_cmplx *c2, mt63_cmplx *aver)
{
    mt63_cmplx sx;
    int i, s, d;

    s = 2 * 4;
    d = 64 * 4;
    sx.re = sx.im = 0.0;
    for (i = 0; i < d; i += s) {
        sx.re += c1[i].re;
        sx.im += c1[i].im;
        sx.re += c2[i].re;
        sx.im += c2[i].im;
    }
    aver[0].re = sx.re / 64;
    aver[0].im = sx.im / 64;
    for (i = 0; i < 64 - s;) {
        sx.re -= c1[i].re;
        sx.im -= c1[i].im;
        sx.re -= c2[i].re;
        sx.im -= c2[i].im;
        sx.re += c1[i + d].re;
        sx.im -= c1[i + d].im;
        sx.re += c2[i + d].re;
        sx.im -= c2[i + d].im;
        i += s;
        aver[i].re = sx.re / 64;
        aver[i].im = sx.im / 64;
    }
}

static void mt63_sync_process(mt63_rx_t *r,
    const mt63_cmplx *slice)
{
    int i, k, s, s2, j, sel;
    double pwr, pmax, freq_ofs, symb_shift, symb_conf;
    double ii, qq, pi, qi, a, f0, fl, fu, w0, w1;
    mt63_cmplx correl, symb_time;
    double rms;

    r->sync_ptr = (r->sync_ptr + 1) & 3;
    for (i = 0; i < 512; i++) {
        int rv = r->fft.brevid[i];

        r->fft_buff[rv].re =
            slice[i].re * mt63_symbol_shape[i];
        r->fft_buff[rv].im =
            slice[i].im * mt63_symbol_shape[i];
    }
    mt63_fft_core(&r->fft, r->fft_buff);
    for (i = 0; i < MT63_SCAN_LEN; i++) {
        int idx = (r->scan_first + i) & 511;
        double iv = r->fft_buff[idx].re;
        double qv = r->fft_buff[idx].im;
        double vpi, vqi, di, dq;

        pwr = iv * iv + qv * qv;
        if (pwr > 0.0) {
            double mag = sqrt(pwr);

            di = (iv * iv - qv * qv) / mag;
            dq = (2 * iv * qv) / mag;
        } else {
            di = 0.0;
            dq = 0.0;
        }
        mt63_lowpass2_d(pwr, &r->power_mid[i],
            &r->power_out[i], r->w1p, r->w2p, r->w5p);
        vpi = r->sync_pipe[r->sync_ptr][i].re *
            r->sync_phcorr[i].re -
            r->sync_pipe[r->sync_ptr][i].im *
            r->sync_phcorr[i].im;
        vqi = r->sync_pipe[r->sync_ptr][i].re *
            r->sync_phcorr[i].im +
            r->sync_pipe[r->sync_ptr][i].im *
            r->sync_phcorr[i].re;
        correl.re = dq * vqi + di * vpi;
        correl.im = dq * vpi - di * vqi;
        mt63_lowpass2_c(correl, &r->correl_mid[r->sync_ptr][i],
            &r->correl_out[r->sync_ptr][i], r->w1, r->w2,
            r->w5);
        r->sync_pipe[r->sync_ptr][i].re = di;
        r->sync_pipe[r->sync_ptr][i].im = dq;
    }
    if (r->sync_ptr != (r->symb_ptr ^ 2))
        return;
    for (s = 0; s < 4; s++) {
        mt63_cmplx *norm = r->correl_norm[s];
        mt63_cmplx *corr = r->correl_out[s];

        for (i = 0; i < MT63_SCAN_LEN; i++) {
            if (r->power_out[i] > 0.0) {
                norm[i].re =
                    corr[i].re / r->power_out[i];
                norm[i].im =
                    corr[i].im / r->power_out[i];
            } else {
                norm[i].re = 0.0;
                norm[i].im = 0.0;
            }
        }
    }
    for (s = 0, s2 = 2; s < 4; s++, s2 = (s2 + 1) & 3) {
        for (k = 0; k < 2 * 4; k++)
            mt63_correl_sum(r->correl_norm[s] + k,
                r->correl_norm[s2] + k + 4,
                r->correl_aver[s] + k);
    }
    for (i = 0; i < r->fit_len; i++) {
        r->symb_fit[i].re =
            mt63_ampl(r->correl_aver[0][i]) -
            mt63_ampl(r->correl_aver[2][i]);
        r->symb_fit[i].im =
            mt63_ampl(r->correl_aver[1][i]) -
            mt63_ampl(r->correl_aver[3][i]);
    }
    pmax = mt63_find_max_power_pos(r->symb_fit + 2,
        r->fit_len - 4, &j);
    j += 2;
    k = (j - r->symb_fit_pos) / 4;
    if (k > 1)
        j -= (k - 1) * 4;
    else if (k < -1)
        j -= (k + 1) * 4;
    r->symb_fit_pos = j;
    if (pmax > 0.0) {
        symb_conf = mt63_ampl(r->symb_fit[j]) +
            0.5 * (mt63_ampl(r->symb_fit[j + 1]) +
                mt63_ampl(r->symb_fit[j - 1]));
        symb_conf *= 0.5;
        ii = r->symb_fit[j].re +
            0.5 * (r->symb_fit[j - 1].re +
                r->symb_fit[j + 1].re);
        qq = r->symb_fit[j].im +
            0.5 * (r->symb_fit[j - 1].im +
                r->symb_fit[j + 1].im);
        symb_time.re = ii;
        symb_time.im = qq;
        symb_shift = atan2(qq, ii) / (2 * M_PI) * 4;
        if (symb_shift < 0)
            symb_shift += 4;
        pi = mt63_scal_prod2(ii, qq, r->symb_fit[j]) +
            0.7 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j - 1]) +
            0.7 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j + 1]);
        qi = 0.7 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j + 1]) -
            0.7 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j - 1]) +
            0.5 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j + 2]) -
            0.5 * mt63_scal_prod2(ii, qq,
                r->symb_fit[j - 2]);
        freq_ofs = j + atan2(qi, pi) / (2.0 * M_PI / 8);
        i = (int)floor(freq_ofs + 0.5);
        s = (int)floor(symb_shift);
        s2 = (s + 1) & 3;
        w0 = s + 1 - symb_shift;
        w1 = symb_shift - s;
        a = (0.5 * 512) / 200;
        ii = w0 * r->correl_aver[s][i].re +
            w1 * r->correl_aver[s2][i].re;
        qq = w0 * r->correl_aver[s][i].im +
            w1 * r->correl_aver[s2][i].im;
        f0 = i + atan2(qq, ii) / (2.0 * M_PI) * a - freq_ofs;
        fl = f0 - a;
        fu = f0 + a;
        if (fabs(fl) < fabs(f0))
            freq_ofs += (fabs(fu) < fabs(fl)) ? fu : fl;
        else
            freq_ofs += (fabs(fu) < fabs(f0)) ? fu : f0;
    } else {
        symb_time.re = symb_time.im = 0.0;
        symb_conf = 0.0;
        symb_shift = 0.0;
        freq_ofs = 0.0;
    }
    if (r->sync_locked) {
        if (mt63_scal_prod(symb_time, r->aver_symb) < 0.0) {
            symb_time.re = -symb_time.re;
            symb_time.im = -symb_time.im;
            freq_ofs -= 4;
        }
        a = 2 * 4;
        k = (int)floor((freq_ofs - r->aver_freq) / a + 0.5);
        freq_ofs -= k * a;
        a = (0.5 * 512) / 200;
        f0 = freq_ofs - r->aver_freq;
        fl = f0 - a;
        fu = f0 + a;
        if (fabs(fl) < fabs(f0))
            freq_ofs += (fabs(fu) < fabs(fl)) ? a : -a;
        else
            freq_ofs += (fabs(fu) < fabs(f0)) ? a : 0.0;
    } else {
        if (mt63_scal_prod(symb_time,
            r->symb_pipe[r->track_ptr]) < 0.0) {
            symb_time.re = -symb_time.re;
            symb_time.im = -symb_time.im;
            freq_ofs -= 4;
        }
        a = 2 * 4;
        k = (int)floor(freq_ofs / a + 0.5);
        freq_ofs -= k * a;
        f0 = freq_ofs - r->freq_pipe[r->track_ptr];
        fl = f0 - a;
        fu = f0 + a;
        if (fabs(fl) < fabs(f0))
            freq_ofs += (fabs(fu) < fabs(fl)) ? a : -a;
        else
            freq_ofs += (fabs(fu) < fabs(f0)) ? a : 0.0;
    }
    r->track_ptr += 1;
    if (r->track_ptr >= r->integ_len)
        r->track_ptr -= r->integ_len;
    r->symb_pipe[r->track_ptr] = symb_time;
    r->freq_pipe[r->track_ptr] = freq_ofs;
    mt63_sel_fit_aver_c(r->symb_pipe, r->integ_len, 3.0, 4,
        &r->aver_symb, &rms, &sel);
    mt63_sel_fit_aver_d(r->freq_pipe, r->integ_len, 2.5, 4,
        &r->aver_freq, &rms, &sel);
    r->sync_fdev = rms;
    symb_conf = mt63_ampl(r->aver_symb);
    r->sync_conf = symb_conf;
    r->sync_fofs = r->aver_freq;
    if (symb_conf > 0.0) {
        symb_shift = atan2(r->aver_symb.im, r->aver_symb.re) /
            (2 * M_PI) * 200;
        if (symb_shift < 0.0)
            symb_shift += 200;
        r->symb_ptr = (int)floor(
            atan2(r->aver_symb.im, r->aver_symb.re) /
            (2 * M_PI) * 4);
        if (r->symb_ptr < 0)
            r->symb_ptr += 4;
        r->sync_shift = symb_shift;
    }
    if (r->sync_locked) {
        if (r->sync_conf < r->hold_thres || r->sync_fdev > 0.250)
            r->sync_locked = 0;
    } else {
        if (r->sync_conf > r->lock_thres && r->sync_fdev < 0.125)
            r->sync_locked = 1;
    }
    r->sync_conf *= 0.5;
}

static int mt63_data_process(mt63_rx_t *r,
    const mt63_cmplx *even, const mt63_cmplx *odd,
    double freq_ofs, int time_dist)
{
    int i, c, rr, incr, p;
    mt63_cmplx freq, phas, dtmp, ftmp;
    double iv, qv, pv;

    pv = (-2 * M_PI * freq_ofs) / 512;
    freq.re = cos(pv);
    freq.im = sin(pv);
    phas.re = 1.0;
    phas.im = 0.0;
    for (i = 0; i < 512; i++) {
        rr = r->fft.brevid[i];
        iv = even[i].re * phas.re - even[i].im * phas.im;
        qv = even[i].re * phas.im + even[i].im * phas.re;
        r->fft_buff[rr].re = iv * mt63_symbol_shape[i];
        r->fft_buff[rr].im = qv * mt63_symbol_shape[i];
        iv = odd[i].re * phas.re - odd[i].im * phas.im;
        qv = odd[i].re * phas.im + odd[i].im * phas.re;
        r->fft_buff2[rr].re = iv * mt63_symbol_shape[i];
        r->fft_buff2[rr].im = qv * mt63_symbol_shape[i];
        dtmp.re = phas.re * freq.re - phas.im * freq.im;
        dtmp.im = phas.re * freq.im + phas.im * freq.re;
        phas = dtmp;
    }
    mt63_fft_core(&r->fft, r->fft_buff);
    mt63_fft_core(&r->fft, r->fft_buff2);
    incr = (time_dist * 4) & 511;
    p = (time_dist * r->data_scan_first) & 511;
    /* Upstream starts the scan unmasked and reads past the FFT
     * window for out-of-range centers; the mask keeps defined
     * centers identical and defined behavior everywhere. */
    c = r->data_scan_first & 511;
    for (i = 0; i < MT63_DATA_SCAN_LEN;) {
        phas = r->fft.twid[p];
        dtmp.re = r->ref_slice[i].re * phas.re -
            r->ref_slice[i].im * phas.im;
        dtmp.im = r->ref_slice[i].re * phas.im +
            r->ref_slice[i].im * phas.re;
        r->data_vect[i].re = r->fft_buff[c].re * dtmp.re +
            r->fft_buff[c].im * dtmp.im;
        r->data_vect[i].im = r->fft_buff[c].im * dtmp.re -
            r->fft_buff[c].re * dtmp.im;
        mt63_lowpass2_d(mt63_power(r->fft_buff[c]),
            &r->data_pwr_mid[i], &r->data_pwr_out[i], r->dw1,
            r->dw2, r->dw5);
        r->ref_slice[i++] = r->fft_buff[c];
        c = (c + 4) & 511;
        p = (p + incr) & 511;
        phas = r->fft.twid[p];
        dtmp.re = r->ref_slice[i].re * phas.re -
            r->ref_slice[i].im * phas.im;
        dtmp.im = r->ref_slice[i].re * phas.im +
            r->ref_slice[i].im * phas.re;
        r->data_vect[i].re = r->fft_buff2[c].re * dtmp.re +
            r->fft_buff2[c].im * dtmp.im;
        r->data_vect[i].im = r->fft_buff2[c].im * dtmp.re -
            r->fft_buff2[c].re * dtmp.im;
        mt63_lowpass2_d(mt63_power(r->fft_buff2[c]),
            &r->data_pwr_mid[i], &r->data_pwr_out[i], r->dw1,
            r->dw2, r->dw5);
        r->ref_slice[i++] = r->fft_buff2[c];
        c = (c + 4) & 511;
        p = (p + incr) & 511;
    }
    pv = (-time_dist * 2 * M_PI * freq_ofs) / 512;
    freq.re = cos(pv);
    freq.im = sin(pv);
    for (i = 0; i < MT63_DATA_SCAN_LEN; i++) {
        ftmp.re = r->data_vect[i].re * freq.re -
            r->data_vect[i].im * freq.im;
        ftmp.im = r->data_vect[i].re * freq.im +
            r->data_vect[i].im * freq.re;
        r->data_vect[i] = r->data_pipe[r->data_pipe_ptr][i];
        r->data_pipe[r->data_pipe_ptr][i] = ftmp;
    }
    r->data_pipe_ptr += 1;
    if (r->data_pipe_ptr >= r->data_pipe_len)
        r->data_pipe_ptr = 0;
    for (i = 0; i < MT63_DATA_SCAN_LEN; i++) {
        if (r->data_pwr_out[i] > 0.0) {
            pv = r->data_vect[i].re / r->data_pwr_out[i];
            if (pv > 1.0)
                pv = 1.0;
            else if (pv < -1.0)
                pv = -1.0;
            r->data_phase[i] = pv;
        } else
            r->data_phase[i] = 0.0;
    }
    mt63_dec_process(&r->dec, r->data_phase);
    r->snr = r->dec.snr;
    return r->dec.output;
}

static void mt63_rx_process(mt63_rx_t *r, const double *in,
    int inlen, char *chars, int *nchars)
{
    int o, s1, s2;

    o = mt63_split_process(&r->split, in, inlen, r->split_out);
    {
        int dspdelay = r->proc_dspdelay + 512 + 200;
        int size = 2 * dspdelay;
        int i;

        if (r->line_len + o > size) {
            for (i = 0; i < dspdelay; i++)
                r->line[i] = r->line[r->line_len - dspdelay +
                    i];
            r->line_len = dspdelay;
        }
        for (i = 0; i < o; i++)
            r->line[r->line_len + i] = r->split_out[i];
        r->line_len += o;
    }
    {
        int inp_off = r->line_len - o;

        while (r->sync_proc_ptr + 512 < o) {
            mt63_sync_process(r,
                r->line + inp_off + r->sync_proc_ptr);
            if (r->sync_ptr == r->symb_ptr) {
                s1 = r->sync_proc_ptr - r->proc_dspdelay +
                    ((int)r->sync_shift - r->symb_ptr * 50);
                s2 = s1 + 200 / 2;
                *chars++ = (char)mt63_data_process(r,
                    r->line + inp_off + s1,
                    r->line + inp_off + s2, r->sync_fofs,
                    s1 - r->data_proc_ptr);
                (*nchars)++;
                r->data_proc_ptr = s1;
            }
            r->sync_proc_ptr += 50;
        }
        r->sync_proc_ptr -= o;
        r->data_proc_ptr -= o;
    }
}

static int mt63_bandwidth(fldi_mt63_variant_t variant)
{
    switch (variant) {
    case FLDI_MT63_500S:
    case FLDI_MT63_500L:
        return 500;
    case FLDI_MT63_1000S:
    case FLDI_MT63_1000L:
        return 1000;
    default:
        return 2000;
    }
}

static int mt63_long(fldi_mt63_variant_t variant)
{
    return variant == FLDI_MT63_500L ||
        variant == FLDI_MT63_1000L ||
        variant == FLDI_MT63_2000L;
}

void fldi_mt63_default_config(fldi_mt63_config_t *cfg)
{
    if (cfg == NULL)
        return;
    cfg->variant = FLDI_MT63_1000S;
    cfg->center_hz = 1500.0f;
    cfg->txlevel_db = -3.0f;
    cfg->eight_bit = 1;
    cfg->long_integral = 0;
    cfg->use_tones = 1;
    cfg->two_tones = 1;
    cfg->tone_duration = 4;
    cfg->squelch_open = 1;
    cfg->squelch_level = 5.0f;
}

int fldi_mt63_native_rate(fldi_mt63_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_MT63_VARIANT_COUNT)
        return -1;
    return MT63_RATE;
}

static int mt63_valid(const fldi_mt63_config_t *cfg)
{
    if (cfg == NULL)
        return 0;
    if (cfg->variant < 0 ||
        cfg->variant >= FLDI_MT63_VARIANT_COUNT)
        return 0;
    if (!(cfg->center_hz >= 0.0f && cfg->center_hz <= 4000.0f))
        return 0;
    if (!isfinite(cfg->txlevel_db))
        return 0;
    if (!isfinite(cfg->squelch_level))
        return 0;
    if (cfg->tone_duration < 0 || cfg->tone_duration > 60)
        return 0;
    return 1;
}

static void mt63_build(fldi_mt63_t *m)
{
    double freq = m->cfg.center_hz;
    int integ = m->cfg.long_integral ? 32 : 16;

    m->bandwidth = mt63_bandwidth(m->cfg.variant);
    m->txlevel = pow(10.0, m->cfg.txlevel_db / 20.0);
    if (m->txlevel > 0.95)
        m->txlevel = 0.95;
    mt63_tx_preset(&m->tx, freq, m->bandwidth,
        mt63_long(m->cfg.variant));
    m->tx.maxval = 0.0;
    m->tx.begun = 0;
    mt63_rx_preset(&m->rx, freq, m->bandwidth,
        mt63_long(m->cfg.variant), integ);
}

fldi_mt63_t *fldi_mt63_alloc(const fldi_mt63_config_t *cfg)
{
    fldi_mt63_config_t dflt;
    fldi_mt63_t *m;

    if (cfg == NULL) {
        fldi_mt63_default_config(&dflt);
        cfg = &dflt;
    }
    if (!mt63_valid(cfg))
        return NULL;
    m = (fldi_mt63_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    mt63_rand_init(&m->tx.rand);
    mt63_build(m);
    return m;
}

void fldi_mt63_free(fldi_mt63_t *m)
{
    if (m == NULL)
        return;
    free(m);
}

int fldi_mt63_apply_config(fldi_mt63_t *m,
    const fldi_mt63_config_t *cfg)
{
    if (m == NULL || !mt63_valid(cfg))
        return -1;
    m->cfg = *cfg;
    mt63_build(m);
    return 0;
}

void fldi_mt63_reset_rx(fldi_mt63_t *m)
{
    double freq;
    int integ;

    if (m == NULL)
        return;
    freq = m->cfg.center_hz;
    integ = m->cfg.long_integral ? 32 : 16;
    mt63_rx_preset(&m->rx, freq, m->bandwidth,
        mt63_long(m->cfg.variant), integ);
}

static void mt63_emit(fldi_mt63_t *m, char *out, int cap,
    int *produced, char c)
{
    unsigned int u = (unsigned char)c;

    if (u < 8 && !m->rx.escape)
        return;
    if (u == 127) {
        m->rx.escape = 1;
        return;
    }
    if (m->rx.escape) {
        m->rx.escape = 0;
        u += 128;
    }
    if (*produced < cap)
        out[*produced] = (char)(u & 0xFFu);
    (*produced)++;
}

int fldi_mt63_rx_feed(fldi_mt63_t *m, const float *samples,
    int n, char *out, int cap)
{
    int pos = 0, produced = 0;
    double blk[MT63_RX_CHUNK];

    if (m == NULL || n < 0 || (n > 0 && samples == NULL))
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (n > 0)
        m->rx.flushbuffer = 1;
    while (pos < n) {
        int len = n - pos > MT63_RX_CHUNK ?
            MT63_RX_CHUNK : n - pos;
        char chars[MT63_RX_CHUNK / 64 + 8];
        int nchars = 0, i;

        for (i = 0; i < len; i++)
            blk[i] = (double)samples[pos + i];
        mt63_rx_process(&m->rx, blk, len, chars, &nchars);
        if (!m->cfg.squelch_open &&
            m->rx.snr < m->cfg.squelch_level)
            nchars = 0;
        for (i = 0; i < nchars; i++)
            mt63_emit(m, out, cap, &produced, chars[i]);
        pos += len;
    }
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_mt63_rx_max_chars(const fldi_mt63_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / 256 + 4;
}

int fldi_mt63_rx_flush(fldi_mt63_t *m, char *out, int cap)
{
    double blk[512];
    char chars[512 / 64 + 8];
    int produced = 0, nchars, i;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (!m->rx.flushbuffer)
        return 0;
    for (i = 0; i < 512; i++)
        blk[i] = 0.0;
    nchars = 0;
    mt63_rx_process(&m->rx, blk, 512, chars, &nchars);
    while (m->rx.sync_locked) {
        for (i = 0; i < nchars; i++)
            mt63_emit(m, out, cap, &produced, chars[i]);
        nchars = 0;
        mt63_rx_process(&m->rx, blk, 512, chars, &nchars);
    }
    m->rx.flushbuffer = 0;
    if (produced > cap)
        return -2;
    return produced;
}

static void mt63_tx_out(fldi_mt63_t *m, double v, float *out,
    int cap, int *produced)
{
    v *= m->txlevel;
    if (v > 0.95)
        v = 0.95;
    else if (v < -0.95)
        v = -0.95;
    if (*produced < cap)
        out[*produced] = (float)v;
    (*produced)++;
}

static void mt63_tx_block(fldi_mt63_t *m, float *out, int cap,
    int *produced)
{
    double max = 0.0;
    int i;

    for (i = 0; i < m->tx.comb_len; i++) {
        double a = fabs(m->tx.comb_out[i]);

        if (a > max)
            max = a;
    }
    if (max > m->tx.maxval)
        m->tx.maxval = max;
    for (i = 0; i < m->tx.comb_len; i++)
        mt63_tx_out(m,
            m->tx.comb_out[i] * 1.0 / m->tx.maxval, out,
            cap, produced);
}

static void mt63_tx_prime(fldi_mt63_t *m)
{
    int i;

    for (i = 0; i < m->tx.interleave; i++)
        mt63_tx_send_char(&m->tx, 0);
    m->tx.begun = 1;
}

int fldi_mt63_tx_begin(fldi_mt63_t *m, float *out, int cap)
{
    int produced = 0;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    m->tx.maxval = 0.0;
    if (m->cfg.use_tones) {
        double txoff = m->cfg.center_hz;
        double w1 =
            2 * M_PI * (txoff - m->bandwidth / 2.0) / 8000;
        double w2 = 2 * M_PI *
            (txoff + 31.0 * m->bandwidth / 64.0) / 8000;
        double phi1 = 0.0;
        double phi2 = 0.0;
        int num = 8000 * m->cfg.tone_duration / 512;
        int i, j;

        for (i = 0; i < num; i++) {
            for (j = 0; j < 512; j++) {
                double v = MT63_TONE_AMP *
                    (m->cfg.two_tones ? 0.5 : 1.0) *
                    cos(phi1) + MT63_TONE_AMP *
                    (m->cfg.two_tones ? 0.5 : 0) *
                    cos(phi2);

                phi1 += w1;
                phi2 += w2;
                if (i == 0)
                    v *= 1 - exp(-(double)j / 40);
                if (i == m->cfg.tone_duration - 1)
                    v *= 1 - exp(-(double)(8000 - j) / 40);
                mt63_tx_out(m, v, out, cap, &produced);
            }
        }
    }
    mt63_tx_prime(m);
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_mt63_tx_putc(fldi_mt63_t *m, int c, float *out,
    int cap)
{
    int produced = 0;

    if (m == NULL || c < 0 || c > 255)
        return -1;
    if (cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (!m->tx.begun)
        mt63_tx_prime(m);
    if (c > 255 || (!m->cfg.eight_bit && c > 127))
        c = '.';
    if (c > 127) {
        c &= 127;
        mt63_tx_send_char(&m->tx, 127);
        mt63_tx_block(m, out, cap, &produced);
    }
    mt63_tx_send_char(&m->tx, c);
    mt63_tx_block(m, out, cap, &produced);
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_mt63_tx_end(fldi_mt63_t *m, float *out, int cap)
{
    int produced = 0, flush, i;

    if (m == NULL || cap < 0 || (cap > 0 && out == NULL))
        return -1;
    if (!m->tx.begun)
        mt63_tx_prime(m);
    flush = m->tx.interleave;
    while (--flush) {
        mt63_tx_send_char(&m->tx, 0);
        mt63_tx_block(m, out, cap, &produced);
    }
    mt63_tx_send_jam(&m->tx);
    m->tx.maxval = 0.0;
    for (i = 0; i < m->tx.comb_len; i++) {
        double a = fabs(m->tx.comb_out[i]);

        if (a > m->tx.maxval)
            m->tx.maxval = a;
    }
    for (i = 0; i < m->tx.comb_len; i++)
        mt63_tx_out(m, m->tx.comb_out[i] * 1.0 / m->tx.maxval,
            out, cap, &produced);
    if (produced > cap)
        return -2;
    return produced;
}

int fldi_mt63_tx_begin_span(const fldi_mt63_t *m)
{
    if (m == NULL)
        return -1;
    if (!m->cfg.use_tones)
        return 0;
    return 8000 * m->cfg.tone_duration / 512 * 512;
}

int fldi_mt63_tx_char_span(const fldi_mt63_t *m)
{
    if (m == NULL)
        return -1;
    return 2 * 200 * m->tx.rate;
}

int fldi_mt63_tx_end_span(const fldi_mt63_t *m)
{
    if (m == NULL)
        return -1;
    return m->tx.interleave * 200 * m->tx.rate;
}
