/* Copyright (c) 2006-2014 Dave Freese, W1HKJ, and others.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * PSK modem ported from FLDigi 4.1.23: src/psk/psk.cxx,
 * src/psk/pskcoeff.cxx, src/psk/pskvaricode.cxx,
 * src/mfsk/mfskvaricode.cxx, src/filters/filters.cxx,
 * src/filters/viterbi.cxx, src/mfsk/interleave.cxx.
 */
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>

#include <fldigi/psk.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PSK_TWOPI (2.0 * M_PI)
#define PSK_PI_2 (M_PI / 2.0)
#define PSK_MAX_CARRIERS 32
#define PSK_FIRLEN 64
#define PSK_FIRBUF 4096
#define PSK_PATHMEM 256
#define PSK_PUNCTURE 128
#define PSK_SQLDECAY 50
#define PSK_VK1 0.99999999999L

static double psk_clamp(double x, double min, double max)
{
    return (x < min) ? min : ((x > max) ? max : x);
}

static double psk_decayavg(double average, double input, int weight)
{
    if (weight <= 1)
        return input;
    return average + (input - average) / weight;
}

static int psk_hweight32(unsigned long w)
{
    w = (w & 0x55555555UL) + ((w >> 1) & 0x55555555UL);
    w = (w & 0x33333333UL) + ((w >> 2) & 0x33333333UL);
    w = (w & 0x0F0F0F0FUL) + ((w >> 4) & 0x0F0F0F0FUL);
    w = (w & 0x00FF00FFUL) + ((w >> 8) & 0x00FF00FFUL);
    w = (w & 0x0000FFFFUL) + ((w >> 16) & 0x0000FFFFUL);
    return (int)(w & 1UL);
}

/* PSK31 varicode for encoding. */
static const char *psk_enc[256] = {
    "1010101011", "1011011011", "1011101101", "1101110111",
    "1011101011", "1101011111", "1011101111", "1011111101",
    "1011111111", "11101111", "11101", "1101101111",
    "1011011101", "11111", "1101110101", "1110101011",
    "1011110111", "1011110101", "1110101101", "1110101111",
    "1101011011", "1101101011", "1101101101", "1101010111",
    "1101111011", "1101111101", "1110110111", "1101010101",
    "1101011101", "1110111011", "1011111011", "1101111111",
    "1", "111111111", "101011111", "111110101",
    "111011011", "1011010101", "1010111011", "101111111",
    "11111011", "11110111", "101101111", "111011111",
    "1110101", "110101", "1010111", "110101111",
    "10110111", "10111101", "11101101", "11111111",
    "101110111", "101011011", "101101011", "110101101",
    "110101011", "110110111", "11110101", "110111101",
    "111101101", "1010101", "111010111", "1010101111",
    "1010111101", "1111101", "11101011", "10101101",
    "10110101", "1110111", "11011011", "11111101",
    "101010101", "1111111", "111111101", "101111101",
    "11010111", "10111011", "11011101", "10101011",
    "11010101", "111011101", "10101111", "1101111",
    "1101101", "101010111", "110110101", "101011101",
    "101110101", "101111011", "1010101101", "111110111",
    "111101111", "111111011", "1010111111", "101101101",
    "1011011111", "1011", "1011111", "101111",
    "101101", "11", "111101", "1011011",
    "101011", "1101", "111101011", "10111111",
    "11011", "111011", "1111", "111",
    "111111", "110111111", "10101", "10111",
    "101", "110111", "1111011", "1101011",
    "11011111", "1011101", "111010101", "1010110111",
    "110111011", "1010110101", "1011010111", "1110110101",
    "1110111101", "1110111111", "1111010101", "1111010111",
    "1111011011", "1111011101", "1111011111", "1111101011",
    "1111101101", "1111101111", "1111110101", "1111110111",
    "1111111011", "1111111101", "1111111111", "10101010101",
    "10101010111", "10101011011", "10101011101", "10101011111",
    "10101101011", "10101101101", "10101101111", "10101110101",
    "10101110111", "10101111011", "10101111101", "10101111111",
    "10110101011", "10110101101", "10110101111", "10110110101",
    "10110110111", "10110111011", "10110111101", "10110111111",
    "10111010101", "10111010111", "10111011011", "10111011101",
    "10111011111", "10111101011", "10111101101", "10111101111",
    "10111110101", "10111110111", "10111111011", "10111111101",
    "10111111111", "11010101011", "11010101101", "11010101111",
    "11010110101", "11010110111", "11010111011", "11010111101",
    "11010111111", "11011010101", "11011010111", "11011011011",
    "11011011101", "11011011111", "11011101011", "11011101101",
    "11011101111", "11011110101", "11011110111", "11011111011",
    "11011111101", "11011111111", "11101010101", "11101010111",
    "11101011011", "11101011101", "11101011111", "11101101011",
    "11101101101", "11101101111", "11101110101", "11101110111",
    "11101111011", "11101111101", "11101111111", "11110101011",
    "11110101101", "11110101111", "11110110101", "11110110111",
    "11110111011", "11110111101", "11110111111", "11111010101",
    "11111010111", "11111011011", "11111011101", "11111011111",
    "11111101011", "11111101101", "11111101111", "11111110101",
    "11111110111", "11111111011", "11111111101", "11111111111",
    "101010101011", "101010101101", "101010101111", "101010110101",
    "101010110111", "101010111011", "101010111101", "101010111111",
    "101011010101", "101011010111", "101011011011", "101011011101",
    "101011011111", "101011101011", "101011101101", "101011101111",
    "101011110101", "101011110111", "101011111011", "101011111101",
    "101011111111", "101101010101", "101101010111", "101101011011"
};

/* The same in a format more suitable for decoding. */
static const unsigned int psk_dec[256] = {
    0x2AB, 0x2DB, 0x2ED, 0x377, 0x2EB, 0x35F, 0x2EF, 0x2FD,
    0x2FF, 0x0EF, 0x01D, 0x36F, 0x2DD, 0x01F, 0x375, 0x3AB,
    0x2F7, 0x2F5, 0x3AD, 0x3AF, 0x35B, 0x36B, 0x36D, 0x357,
    0x37B, 0x37D, 0x3B7, 0x355, 0x35D, 0x3BB, 0x2FB, 0x37F,
    0x001, 0x1FF, 0x15F, 0x1F5, 0x1DB, 0x2D5, 0x2BB, 0x17F,
    0x0FB, 0x0F7, 0x16F, 0x1DF, 0x075, 0x035, 0x057, 0x1AF,
    0x0B7, 0x0BD, 0x0ED, 0x0FF, 0x177, 0x15B, 0x16B, 0x1AD,
    0x1AB, 0x1B7, 0x0F5, 0x1BD, 0x1ED, 0x055, 0x1D7, 0x2AF,
    0x2BD, 0x07D, 0x0EB, 0x0AD, 0x0B5, 0x077, 0x0DB, 0x0FD,
    0x155, 0x07F, 0x1FD, 0x17D, 0x0D7, 0x0BB, 0x0DD, 0x0AB,
    0x0D5, 0x1DD, 0x0AF, 0x06F, 0x06D, 0x157, 0x1B5, 0x15D,
    0x175, 0x17B, 0x2AD, 0x1F7, 0x1EF, 0x1FB, 0x2BF, 0x16D,
    0x2DF, 0x00B, 0x05F, 0x02F, 0x02D, 0x003, 0x03D, 0x05B,
    0x02B, 0x00D, 0x1EB, 0x0BF, 0x01B, 0x03B, 0x00F, 0x007,
    0x03F, 0x1BF, 0x015, 0x017, 0x005, 0x037, 0x07B, 0x06B,
    0x0DF, 0x05D, 0x1D5, 0x2B7, 0x1BB, 0x2B5, 0x2D7, 0x3B5,
    0x3BD, 0x3BF, 0x3D5, 0x3D7, 0x3DB, 0x3DD, 0x3DF, 0x3EB,
    0x3ED, 0x3EF, 0x3F5, 0x3F7, 0x3FB, 0x3FD, 0x3FF, 0x555,
    0x557, 0x55B, 0x55D, 0x55F, 0x56B, 0x56D, 0x56F, 0x575,
    0x577, 0x57B, 0x57D, 0x57F, 0x5AB, 0x5AD, 0x5AF, 0x5B5,
    0x5B7, 0x5BB, 0x5BD, 0x5BF, 0x5D5, 0x5D7, 0x5DB, 0x5DD,
    0x5DF, 0x5EB, 0x5ED, 0x5EF, 0x5F5, 0x5F7, 0x5FB, 0x5FD,
    0x5FF, 0x6AB, 0x6AD, 0x6AF, 0x6B5, 0x6B7, 0x6BB, 0x6BD,
    0x6BF, 0x6D5, 0x6D7, 0x6DB, 0x6DD, 0x6DF, 0x6EB, 0x6ED,
    0x6EF, 0x6F5, 0x6F7, 0x6FB, 0x6FD, 0x6FF, 0x755, 0x757,
    0x75B, 0x75D, 0x75F, 0x76B, 0x76D, 0x76F, 0x775, 0x777,
    0x77B, 0x77D, 0x77F, 0x7AB, 0x7AD, 0x7AF, 0x7B5, 0x7B7,
    0x7BB, 0x7BD, 0x7BF, 0x7D5, 0x7D7, 0x7DB, 0x7DD, 0x7DF,
    0x7EB, 0x7ED, 0x7EF, 0x7F5, 0x7F7, 0x7FB, 0x7FD, 0x7FF,
    0xAAB, 0xAAD, 0xAAF, 0xAB5, 0xAB7, 0xABB, 0xABD, 0xABF,
    0xAD5, 0xAD7, 0xADB, 0xADD, 0xADF, 0xAEB, 0xAED, 0xAEF,
    0xAF5, 0xAF7, 0xAFB, 0xAFD, 0xAFF, 0xB55, 0xB57, 0xB5B
};

static int psk_varidec(unsigned int symbol)
{
    int i;

    for (i = 0; i < 256; i++)
        if (symbol == psk_dec[i])
            return i;
    return -1;
}

/* MFSK varicode shared by the FEC families. */
static const char *psk_mfsk_enc[256] = {
    "11101011100", "11101100000", "11101101000", "11101101100",
    "11101110000", "11101110100", "11101111000", "11101111100",
    "10101000", "11110000000", "11110100000", "11110101000",
    "11110101100", "10101100", "11110110000", "11110110100",
    "11110111000", "11110111100", "11111000000", "11111010000",
    "11111010100", "11111011000", "11111011100", "11111100000",
    "11111101000", "11111101100", "11111110000", "11111110100",
    "11111111000", "11111111100", "100000000000", "101000000000",
    "100", "111000000", "111111100", "1011011000",
    "1010101000", "1010100000", "1000000000", "110111100",
    "111110100", "111110000", "1010110100", "111100000",
    "10100000", "111011000", "111010100", "111101000",
    "11100000", "11110000", "101000000", "101010100",
    "101110100", "101100000", "101101100", "110100000",
    "110000000", "110101100", "111101100", "111111000",
    "1011000000", "111011100", "1010111100", "111010000",
    "1010000000", "10111100", "100000000", "11010100",
    "11011100", "10111000", "11111000", "101010000",
    "101011000", "11000000", "110110100", "101111100",
    "11110100", "11101000", "11111100", "11010000",
    "11101100", "110110000", "11011000", "10110100",
    "10110000", "101011100", "110101000", "101101000",
    "101110000", "101111000", "110111000", "1011101000",
    "1011010000", "1011101100", "1011010100", "1010110000",
    "1010101100", "10100", "1100000", "111000",
    "110100", "1000", "1010000", "1011000",
    "110000", "11000", "10000000", "1110000",
    "101100", "1000000", "11100", "10000",
    "1010100", "1111000", "100000", "101000",
    "1100", "111100", "1101100", "1101000",
    "1110100", "1011100", "1111100", "1011011100",
    "1010111000", "1011100000", "1011110000", "101010000000",
    "101010100000", "101010101000", "101010101100", "101010110000",
    "101010110100", "101010111000", "101010111100", "101011000000",
    "101011010000", "101011010100", "101011011000", "101011011100",
    "101011100000", "101011101000", "101011101100", "101011110000",
    "101011110100", "101011111000", "101011111100", "101100000000",
    "101101000000", "101101010000", "101101010100", "101101011000",
    "101101011100", "101101100000", "101101101000", "101101101100",
    "101101110000", "101101110100", "101101111000", "101101111100",
    "1011110100", "1011111000", "1011111100", "1100000000",
    "1101000000", "1101010000", "1101010100", "1101011000",
    "1101011100", "1101100000", "1101101000", "1101101100",
    "1101110000", "1101110100", "1101111000", "1101111100",
    "1110000000", "1110100000", "1110101000", "1110101100",
    "1110110000", "1110110100", "1110111000", "1110111100",
    "1111000000", "1111010000", "1111010100", "1111011000",
    "1111011100", "1111100000", "1111101000", "1111101100",
    "1111110000", "1111110100", "1111111000", "1111111100",
    "10000000000", "10100000000", "10101000000", "10101010000",
    "10101010100", "10101011000", "10101011100", "10101100000",
    "10101101000", "10101101100", "10101110000", "10101110100",
    "10101111000", "10101111100", "10110000000", "10110100000",
    "10110101000", "10110101100", "10110110000", "10110110100",
    "10110111000", "10110111100", "10111000000", "10111010000",
    "10111010100", "10111011000", "10111011100", "10111100000",
    "10111101000", "10111101100", "10111110000", "10111110100",
    "10111111000", "10111111100", "11000000000", "11010000000",
    "11010100000", "11010101000", "11010101100", "11010110000",
    "11010110100", "11010111000", "11010111100", "11011000000",
    "11011010000", "11011010100", "11011011000", "11011011100",
    "11011100000", "11011101000", "11011101100", "11011110000",
    "11011110100", "11011111000", "11011111100", "11100000000",
    "11101000000", "11101010000", "11101010100", "11101011000"
};

static const unsigned int psk_mfsk_dec[256] = {
    0x75C, 0x760, 0x768, 0x76C, 0x770, 0x774, 0x778, 0x77C,
    0xA8, 0x780, 0x7A0, 0x7A8, 0x7AC, 0xAC, 0x7B0, 0x7B4,
    0x7B8, 0x7BC, 0x7C0, 0x7D0, 0x7D4, 0x7D8, 0x7DC, 0x7E0,
    0x7E8, 0x7EC, 0x7F0, 0x7F4, 0x7F8, 0x7FC, 0x800, 0xA00,
    0x04, 0x1C0, 0x1FC, 0x2D8, 0x2A8, 0x2A0, 0x200, 0x1BC,
    0x1F4, 0x1F0, 0x2B4, 0x1E0, 0xA0, 0x1D8, 0x1D4, 0x1E8,
    0xE0, 0xF0, 0x140, 0x154, 0x174, 0x160, 0x16C, 0x1A0,
    0x180, 0x1AC, 0x1EC, 0x1F8, 0x2C0, 0x1DC, 0x2BC, 0x1D0,
    0x280, 0xBC, 0x100, 0xD4, 0xDC, 0xB8, 0xF8, 0x150,
    0x158, 0xC0, 0x1B4, 0x17C, 0xF4, 0xE8, 0xFC, 0xD0,
    0xEC, 0x1B0, 0xD8, 0xB4, 0xB0, 0x15C, 0x1A8, 0x168,
    0x170, 0x178, 0x1B8, 0x2E8, 0x2D0, 0x2EC, 0x2D4, 0x2B0,
    0x2AC, 0x14, 0x60, 0x38, 0x34, 0x08, 0x50, 0x58,
    0x30, 0x18, 0x80, 0x70, 0x2C, 0x40, 0x1C, 0x10,
    0x54, 0x78, 0x20, 0x28, 0x0C, 0x3C, 0x6C, 0x68,
    0x74, 0x5C, 0x7C, 0x2DC, 0x2B8, 0x2E0, 0x2F0, 0xA80,
    0xAA0, 0xAA8, 0xAAC, 0xAB0, 0xAB4, 0xAB8, 0xABC, 0xAC0,
    0xAD0, 0xAD4, 0xAD8, 0xADC, 0xAE0, 0xAE8, 0xAEC, 0xAF0,
    0xAF4, 0xAF8, 0xAFC, 0xB00, 0xB40, 0xB50, 0xB54, 0xB58,
    0xB5C, 0xB60, 0xB68, 0xB6C, 0xB70, 0xB74, 0xB78, 0xB7C,
    0x2F4, 0x2F8, 0x2FC, 0x300, 0x340, 0x350, 0x354, 0x358,
    0x35C, 0x360, 0x368, 0x36C, 0x370, 0x374, 0x378, 0x37C,
    0x380, 0x3A0, 0x3A8, 0x3AC, 0x3B0, 0x3B4, 0x3B8, 0x3BC,
    0x3C0, 0x3D0, 0x3D4, 0x3D8, 0x3DC, 0x3E0, 0x3E8, 0x3EC,
    0x3F0, 0x3F4, 0x3F8, 0x3FC, 0x400, 0x500, 0x540, 0x550,
    0x554, 0x558, 0x55C, 0x560, 0x568, 0x56C, 0x570, 0x574,
    0x578, 0x57C, 0x580, 0x5A0, 0x5A8, 0x5AC, 0x5B0, 0x5B4,
    0x5B8, 0x5BC, 0x5C0, 0x5D0, 0x5D4, 0x5D8, 0x5DC, 0x5E0,
    0x5E8, 0x5EC, 0x5F0, 0x5F4, 0x5F8, 0x5FC, 0x600, 0x680,
    0x6A0, 0x6A8, 0x6AC, 0x6B0, 0x6B4, 0x6B8, 0x6BC, 0x6C0,
    0x6D0, 0x6D4, 0x6D8, 0x6DC, 0x6E0, 0x6E8, 0x6EC, 0x6F0,
    0x6F4, 0x6F8, 0x6FC, 0x700, 0x740, 0x750, 0x754, 0x758
};

static int psk_mfsk_varidec(unsigned int code)
{
    int i;

    for (i = 0; i < 256; i++)
        if (code == psk_mfsk_dec[i])
            return i;
    return -1;
}

static const double pskcore_filter[PSK_FIRLEN + 1] = {
    4.3453566e-005, -0.00049122414, -0.00078771292, -0.0013507826,
    -0.0021287814, -0.003133466, -0.004366817, -0.0058112187,
    -0.0074249976, -0.0091398882, -0.010860157, -0.012464086,
    -0.013807772, -0.014731191, -0.015067057, -0.014650894,
    -0.013333425, -0.01099166, -0.0075431246, -0.0029527849,
    0.0027546292, 0.0094932775, 0.017113308, 0.025403511,
    0.034099681, 0.042895839, 0.051458575, 0.059444853,
    0.066521003, 0.072381617, 0.076767694, 0.079481619,
    0.080420311, 0.079481619, 0.076767694, 0.072381617,
    0.066521003, 0.059444853, 0.051458575, 0.042895839,
    0.034099681, 0.025403511, 0.017113308, 0.0094932775,
    0.0027546292, -0.0029527849, -0.0075431246, -0.01099166,
    -0.013333425, -0.014650894, -0.015067057, -0.014731191,
    -0.013807772, -0.012464086, -0.010860157, -0.0091398882,
    -0.0074249976, -0.0058112187, -0.004366817, -0.003133466,
    -0.0021287814, -0.0013507826, -0.00078771292, -0.00049122414,
    4.3453566e-005
};

static void psk_raisedcosfilt(double *firc, int len)
{
    double k1 = M_PI * 2.0 / len;
    double k2 = 2.0 * len;
    int i;

    for (i = 0; i <= len; i++)
        firc[i] = (1.0 - cos(k1 * i)) / k2;
}

static void psk_wsincfilt(double *firc, double fc, int len)
{
    double normalize = 0;
    double k1 = 2.0 * M_PI / len;
    double k2 = 2.0 * M_PI * fc;
    double l2 = len / 2.0;
    int i;

    for (i = 0; i <= len; i++)
        if (i == l2)
            firc[i] = 1.0;
        else
            firc[i] = sin(k2 * (i - l2)) / (k2 * (i - l2));
    for (i = 0; i <= len; i++)
        firc[i] = firc[i] *
            (0.42 - 0.5 * cos(k1 * i) + 0.08 * cos(2.0 * k1 * i));
    for (i = 0; i <= len; i++)
        normalize += firc[i];
    for (i = 0; i <= len; i++)
        firc[i] /= normalize;
}

typedef struct {
    double re;
    double im;
} psk_cmplx;

static const psk_cmplx psk_sym_vec_pos[16] = {
    {-1.0, 0.0}, {-0.9238, -0.3826}, {-0.7071, -0.7071},
    {-0.3826, -0.9238}, {0.0, -1.0}, {0.3826, -0.9238},
    {0.7071, -0.7071}, {0.9238, -0.3826}, {1.0, 0.0},
    {0.9238, 0.3826}, {0.7071, 0.7071}, {0.3826, 0.9238},
    {0.0, 1.0}, {-0.3826, 0.9238}, {-0.7071, 0.7071},
    {-0.9238, 0.3826}
};

static const psk_cmplx psk_gray8_pos[8] = {
    {1.0, 0.0}, {0.7071, 0.7071}, {-0.7071, 0.7071},
    {0.0, 1.0}, {0.7071, -0.7071}, {0.0, -1.0},
    {-1.0, 0.0}, {-0.7071, -0.7071}
};

static const unsigned char psk_gray8_soft[8][3] = {
    {25, 0, 25}, {0, 25, 230}, {0, 230, 230}, {25, 255, 25},
    {230, 255, 25}, {255, 230, 230}, {255, 25, 230}, {230, 0, 25}
};

static const psk_cmplx psk_grayx_pos[4] = {
    {0.7071, 0.7071}, {-0.7071, 0.7071},
    {0.7071, -0.7071}, {-0.7071, -0.7071}
};

static const unsigned char psk_grayx_soft[4][2] = {
    {0, 0}, {0, 255}, {255, 255}, {255, 0}
};

/* Soft-decision Viterbi decoder. */
typedef struct {
    int traceback;
    int chunksize;
    int nstates;
    int outsize;
    int *output;
    int *metrics;
    int *history;
    int sequence[PSK_PATHMEM];
    int mettab[2][256];
    unsigned int ptr;
} psk_viterbi;

static int psk_viterbi_init(psk_viterbi *v, int k, int poly1,
    int poly2, int chunksize, int traceback)
{
    int i;

    v->outsize = 1 << k;
    v->nstates = 1 << (k - 1);
    v->output = (int *)malloc((size_t)v->outsize * sizeof(*v->output));
    v->metrics = (int *)malloc(
        (size_t)PSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    v->history = (int *)malloc(
        (size_t)PSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->history));
    if (v->output == NULL || v->metrics == NULL ||
        v->history == NULL) {
        free(v->output);
        free(v->metrics);
        free(v->history);
        v->output = NULL;
        v->metrics = NULL;
        v->history = NULL;
        return -1;
    }
    v->traceback = traceback;
    v->chunksize = chunksize;
    for (i = 0; i < v->outsize; i++) {
        v->output[i] = psk_hweight32((unsigned long)(poly1 & i)) |
            (psk_hweight32((unsigned long)(poly2 & i)) << 1);
    }
    for (i = 0; i < 256; i++) {
        v->mettab[0][i] = 128 - i;
        v->mettab[1][i] = i - 128;
    }
    memset(v->sequence, 0, sizeof(v->sequence));
    memset(v->metrics, 0,
        (size_t)PSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->metrics));
    memset(v->history, 0,
        (size_t)PSK_PATHMEM * (size_t)v->nstates *
        sizeof(*v->history));
    v->ptr = 0;
    return 0;
}

static void psk_viterbi_free(psk_viterbi *v)
{
    free(v->output);
    free(v->metrics);
    free(v->history);
    v->output = NULL;
    v->metrics = NULL;
    v->history = NULL;
}

static int psk_viterbi_traceback(psk_viterbi *v, int *metric)
{
    unsigned int p = (v->ptr - 1) % PSK_PATHMEM;
    int bestmetric = INT_MIN;
    int beststate = 0;
    unsigned int c = 0;
    int i;

    for (i = 0; i < v->nstates; i++) {
        if (v->metrics[p * (unsigned int)v->nstates + i] > bestmetric) {
            bestmetric =
                v->metrics[p * (unsigned int)v->nstates + i];
            beststate = i;
        }
    }
    v->sequence[p] = beststate;
    for (i = 0; i < v->traceback; i++) {
        unsigned int prev = (p - 1) % PSK_PATHMEM;

        v->sequence[prev] =
            v->history[p * (unsigned int)v->nstates +
            v->sequence[p]];
        p = prev;
    }
    if (metric != NULL)
        *metric = v->metrics[p * (unsigned int)v->nstates +
            v->sequence[p]];
    for (i = 0; i < v->chunksize; i++) {
        c = (c << 1) | (unsigned int)(v->sequence[p] & 1);
        p = (p + 1) % PSK_PATHMEM;
    }
    if (metric != NULL)
        *metric = v->metrics[p * (unsigned int)v->nstates +
            v->sequence[p]] - *metric;
    return (int)c;
}

static int psk_viterbi_decode(psk_viterbi *v,
    const unsigned char *sym, int *metric)
{
    unsigned int currptr = v->ptr;
    unsigned int prevptr = (currptr - 1) % PSK_PATHMEM;
    int met[4];
    int n;

    met[0] = v->mettab[0][sym[1]] + v->mettab[0][sym[0]];
    met[1] = v->mettab[0][sym[1]] + v->mettab[1][sym[0]];
    met[2] = v->mettab[1][sym[1]] + v->mettab[0][sym[0]];
    met[3] = v->mettab[1][sym[1]] + v->mettab[1][sym[0]];
    for (n = 0; n < v->nstates; n++) {
        int p0 = n >> 1;
        int p1 = (n + v->nstates) >> 1;
        int m0 = v->metrics[prevptr * (unsigned int)v->nstates + p0] +
            met[v->output[n]];
        int m1 = v->metrics[prevptr * (unsigned int)v->nstates + p1] +
            met[v->output[n + v->nstates]];

        if (m0 > m1) {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m0;
            v->history[currptr * (unsigned int)v->nstates + n] = p0;
        } else {
            v->metrics[currptr * (unsigned int)v->nstates + n] = m1;
            v->history[currptr * (unsigned int)v->nstates + n] = p1;
        }
    }
    v->ptr = (v->ptr + 1) % PSK_PATHMEM;
    if (v->ptr % (unsigned int)v->chunksize == 0)
        return psk_viterbi_traceback(v, metric);
    if (v->metrics[currptr * (unsigned int)v->nstates] > INT_MAX / 2) {
        int total = PSK_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] -= INT_MAX / 2;
    }
    if (v->metrics[currptr * (unsigned int)v->nstates] < INT_MIN / 2) {
        int total = PSK_PATHMEM * v->nstates;

        for (n = 0; n < total; n++)
            v->metrics[n] += INT_MIN / 2;
    }
    return -1;
}

/* Convolutional encoder. */
typedef struct {
    int *output;
    unsigned int shreg;
    unsigned int shregmask;
} psk_encoder;

static int psk_encoder_init(psk_encoder *e, int k, int poly1,
    int poly2)
{
    int size = 1 << k;
    int i;

    e->output = (int *)malloc((size_t)size * sizeof(*e->output));
    if (e->output == NULL)
        return -1;
    for (i = 0; i < size; i++) {
        e->output[i] = psk_hweight32((unsigned long)(poly1 & i)) |
            (psk_hweight32((unsigned long)(poly2 & i)) << 1);
    }
    e->shreg = 0;
    e->shregmask = (unsigned int)(size - 1);
    return 0;
}

static void psk_encoder_free(psk_encoder *e)
{
    free(e->output);
    e->output = NULL;
}

static void psk_encoder_reset(psk_encoder *e)
{
    e->shreg = 0;
}

static int psk_encoder_encode(psk_encoder *e, int bit)
{
    e->shreg = (e->shreg << 1) | (bit ? 1U : 0U);
    return e->output[e->shreg & e->shregmask];
}

/* Block interleaver. */
typedef struct {
    int size;
    int depth;
    int dir;
    int len;
    unsigned char *table;
} psk_interleave;

static int psk_interleave_init(psk_interleave *x, int size,
    int depth, int fwd)
{
    x->size = size;
    x->depth = depth;
    x->dir = fwd;
    x->len = size * size * depth;
    x->table = (unsigned char *)malloc((size_t)x->len);
    if (x->table == NULL)
        return -1;
    memset(x->table, fwd ? 0 : PSK_PUNCTURE, (size_t)x->len);
    return 0;
}

static void psk_interleave_free(psk_interleave *x)
{
    free(x->table);
    x->table = NULL;
}

static void psk_interleave_flush(psk_interleave *x)
{
    memset(x->table, x->dir ? 0 : PSK_PUNCTURE, (size_t)x->len);
}

static void psk_interleave_symbols(psk_interleave *x,
    unsigned char *psyms)
{
    int i, j, k;

    for (k = 0; k < x->depth; k++) {
        for (i = 0; i < x->size; i++) {
            for (j = 0; j < x->size - 1; j++) {
                x->table[x->size * x->size * k + x->size * i + j] =
                    x->table[x->size * x->size * k + x->size * i +
                    j + 1];
            }
        }
        for (i = 0; i < x->size; i++) {
            x->table[x->size * x->size * k + x->size * i +
                x->size - 1] = psyms[i];
        }
        for (i = 0; i < x->size; i++) {
            if (x->dir)
                psyms[i] =
                    x->table[x->size * x->size * k + x->size * i +
                    x->size - i - 1];
            else
                psyms[i] =
                    x->table[x->size * x->size * k + x->size * i + i];
        }
    }
}

static void psk_interleave_bits(psk_interleave *x,
    unsigned int *pbits)
{
    unsigned char syms[4];
    int i;

    for (i = 0; i < x->size; i++)
        syms[i] = (unsigned char)((*pbits >>
            (unsigned int)(x->size - i - 1)) & 1U);
    psk_interleave_symbols(x, syms);
    *pbits = 0;
    for (i = 0; i < x->size; i++)
        *pbits = (*pbits << 1) | syms[i];
}

/* Decimating complex FIR filter. */
typedef struct {
    int length;
    int decimation;
    int pointer;
    int counter;
    double *itaps;
    double *qtaps;
    double ibuf[PSK_FIRBUF];
    double qbuf[PSK_FIRBUF];
} psk_fir;

static int psk_fir_init(psk_fir *f, int len, int dec,
    const double *taps)
{
    int i;

    f->itaps = (double *)malloc((size_t)len * sizeof(double));
    f->qtaps = (double *)malloc((size_t)len * sizeof(double));
    if (f->itaps == NULL || f->qtaps == NULL) {
        free(f->itaps);
        free(f->qtaps);
        f->itaps = NULL;
        f->qtaps = NULL;
        return -1;
    }
    for (i = 0; i < PSK_FIRBUF; i++)
        f->ibuf[i] = f->qbuf[i] = 0.0;
    for (i = 0; i < len; i++) {
        f->itaps[i] = taps[i];
        f->qtaps[i] = taps[i];
    }
    f->length = len;
    f->decimation = dec;
    f->pointer = len;
    f->counter = 0;
    return 0;
}

static void psk_fir_free(psk_fir *f)
{
    free(f->itaps);
    free(f->qtaps);
    f->itaps = NULL;
    f->qtaps = NULL;
}

static double psk_fir_mac(const double *a, const double *b,
    unsigned int size)
{
    double sum = 0.0;
    double sum2 = 0.0;
    double sum3 = 0.0;
    double sum4 = 0.0;

    for (; size > 3; size -= 4, a += 4, b += 4) {
        sum += a[0] * b[0];
        sum2 += a[1] * b[1];
        sum3 += a[2] * b[2];
        sum4 += a[3] * b[3];
    }
    for (; size; --size)
        sum += (*a++) * (*b++);
    return sum + sum2 + sum3 + sum4;
}

/* Returns 1 every decimation-th sample with out valid. */
static int psk_fir_run(psk_fir *f, psk_cmplx in, psk_cmplx *out)
{
    f->ibuf[f->pointer] = in.re;
    f->qbuf[f->pointer] = in.im;
    f->counter++;
    if (f->counter == f->decimation) {
        out->re = psk_fir_mac(&f->ibuf[f->pointer - f->length],
            f->itaps, (unsigned int)f->length);
        out->im = psk_fir_mac(&f->qbuf[f->pointer - f->length],
            f->qtaps, (unsigned int)f->length);
    }
    f->pointer++;
    if (f->pointer == PSK_FIRBUF) {
        memmove(f->ibuf, f->ibuf + PSK_FIRBUF - f->length,
            (size_t)f->length * sizeof(double));
        memmove(f->qbuf, f->qbuf + PSK_FIRBUF - f->length,
            (size_t)f->length * sizeof(double));
        f->pointer = f->length;
    }
    if (f->counter == f->decimation) {
        f->counter = 0;
        return 1;
    }
    return 0;
}

typedef struct {
    int samplerate;
    int symbollen;
    int dcdbits;
    int numcarriers;
    double separation;
    int idepth;
    int flushlength;
    int fir_pskcore;
    int qpsk;
    int pskr;
    int psk8;
    int xpsk;
    int disablefec;
    int puncturing;
    int pskviterbi;
    int vestigial;
    int ofdm_fec;
    double ofdm_center;
    int vk;
    int vpoly1;
    int vpoly2;
    int vchunk;
    int vtraceback;
    int has_enc;
    int has_dec2;
    int has_txinlv;
    int has_rxinlv;
} psk_mode_def;

static const psk_mode_def psk_modes[FLDI_PSK_VARIANT_COUNT] = {
    {8000, 256, 32, 1, 1.4, 2, 0, 1,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 128, 64, 1, 1.4, 2, 0, 1,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 128, 64, 1, 1.4, 2, 0, 1,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 0, 0},
    {8000, 64, 128, 1, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 32, 256, 1, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 16, 512, 1, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 8, 128, 1, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 256, 32, 1, 1.4, 2, 0, 1,
     1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     5, 0x17, 0x19, 8, 60, 1, 0, 0, 0},
    {8000, 128, 64, 1, 1.4, 2, 0, 1,
     1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     5, 0x17, 0x19, 8, 60, 1, 0, 0, 0},
    {8000, 64, 128, 1, 1.4, 2, 0, 0,
     1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     5, 0x17, 0x19, 8, 60, 1, 0, 0, 0},
    {8000, 32, 256, 1, 1.4, 2, 0, 0,
     1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     5, 0x17, 0x19, 8, 60, 1, 0, 0, 0},
    {8000, 16, 512, 1, 1.4, 2, 0, 0,
     1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     5, 0x17, 0x19, 8, 60, 1, 0, 0, 0},
    {16000, 128, 128, 1, 1.4, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 1, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {16000, 64, 256, 1, 1.4, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 1, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {16000, 32, 512, 1, 1.4, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 1, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {16000, 16, 1024, 1, 1.4, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 1, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {16000, 128, 128, 1, 1.4, 384, 55, 0,
     0, 0, 1, 0, 0, 0, 0, 1, 0, 0.0,
     13, 016461, 012767, 4, 130, 1, 1, 1, 1},
    {16000, 64, 256, 1, 1.4, 512, 65, 0,
     0, 0, 1, 0, 0, 0, 0, 1, 0, 0.0,
     13, 016461, 012767, 4, 130, 1, 1, 1, 1},
    {16000, 128, 128, 1, 1.4, 384, 55, 0,
     0, 0, 1, 0, 0, 0, 0, 1, 0, 0.0,
     16, 0152711, 0126723, 4, 192, 1, 1, 1, 1},
    {16000, 64, 256, 1, 1.4, 512, 65, 0,
     0, 0, 1, 0, 0, 0, 0, 1, 0, 0.0,
     16, 0152711, 0126723, 4, 192, 1, 1, 1, 1},
    {16000, 32, 512, 1, 1.4, 640, 80, 0,
     0, 0, 1, 0, 0, 1, 0, 1, 0, 0.0,
     13, 016461, 012767, 4, 208, 1, 0, 1, 1},
    {16000, 16, 1024, 1, 1.4, 512, 120, 0,
     0, 0, 1, 0, 0, 1, 1, 1, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {16000, 13, 2048, 1, 1.4, 512, 175, 0,
     0, 0, 1, 0, 0, 1, 1, 1, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {16000, 256, 192, 4, 2.0, 2000, 200, 0,
     0, 0, 0, 1, 0, 0, 0, 1, 1, 1500.0,
     15, 044735, 063057, 4, 150, 1, 0, 1, 1},
    {16000, 128, 384, 3, 2.0, 3600, 360, 0,
     0, 0, 1, 0, 0, 0, 0, 1, 1, 1500.0,
     13, 016461, 012767, 4, 130, 1, 1, 1, 1},
    {16000, 128, 1536, 8, 2.0, 4800, 480, 0,
     0, 0, 1, 0, 0, 1, 0, 1, 1, 1325.0,
     11, 03073, 02365, 4, 154, 1, 0, 1, 1},
    {16000, 64, 1536, 4, 2.0, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 1, 0, 1325.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {16000, 64, 1536, 7, 2.0, 2, 0, 0,
     0, 0, 1, 0, 1, 0, 0, 0, 0, 2250.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 64, 128, 1, 1.4, 40, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 256, 1, 1.4, 80, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 16, 512, 1, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 8, 512, 1, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 128, 128, 4, 1.4, 80, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 128, 512, 5, 1.4, 260, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 128, 512, 10, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 128, 512, 20, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 128, 512, 32, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 64, 512, 4, 1.4, 80, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 64, 512, 5, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 64, 512, 10, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 64, 128, 12, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 64, 512, 12, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 64, 512, 16, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 512, 2, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 512, 3, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 1024, 5, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 512, 6, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 32, 1024, 6, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 32, 1024, 7, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 16, 512, 2, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 16, 512, 4, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 16, 1024, 2, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 16, 1024, 3, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 16, 1024, 4, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 10, 512, 2, 1.4, 2, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 10, 1024, 2, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1},
    {8000, 8, 1024, 2, 1.4, 160, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0,
     0, 0, 0, 0, 0, 0, 0, 0, 0},
    {8000, 8, 1024, 2, 1.4, 160, 0, 0,
     0, 1, 0, 0, 0, 0, 0, 0, 0, 0.0,
     7, 0x6d, 0x4f, 4, 84, 1, 1, 1, 1}
};

struct fldi_psk {
    fldi_psk_config_t cfg;
    const psk_mode_def *def;
    int symbits;
    double sc_bw;
    double inter_carrier;
    double bandwidth;
    double frequency;
    double tx_mult;
    int reverse;
    int squelch_on;
    double squelch_level;
    int afc_on;
    psk_fir fir1[PSK_MAX_CARRIERS];
    psk_fir fir2[PSK_MAX_CARRIERS];
    int has_enc;
    psk_encoder enc;
    int has_dec;
    psk_viterbi dec;
    int has_dec2;
    psk_viterbi dec2;
    int has_txinlv;
    psk_interleave txinlv;
    int has_rxinlv;
    psk_interleave rxinlv;
    int has_rxinlv2;
    psk_interleave rxinlv2;
    double *tx_shape;
    double phaseacc[PSK_MAX_CARRIERS];
    psk_cmplx prevsymbol[PSK_MAX_CARRIERS];
    unsigned int shreg;
    unsigned int shreg2;
    unsigned int bitshreg;
    int rxbitstate;
    unsigned char symbolpair[2];
    double fecmet;
    double fecmet2;
    double lastphase8;
    double lastphasex;
    double averageamp;
    int dcdoffcounter;
    double phase;
    double freqerr;
    int bits;
    double bitclk;
    double syncbuf[16];
    unsigned int dcdshreg;
    int dcd;
    int dcdbits;
    psk_cmplx quality;
    double metric;
    double afcmetric;
    int symbols;
    int acc_symbols;
    int char_symbols;
    int ovhd_symbols;
    int txsymbols[PSK_MAX_CARRIERS];
    int preamble;
    int tx_nofec;
    int has_vsfft;
    int vsfft_len;
    int vsfft_first;
    int vsfft_last;
    int vsfft_ptr;
    int vsfft_count;
    double vsfft_k2;
    psk_cmplx *vsfft_vrot;
    psk_cmplx *vsfft_bins;
    psk_cmplx *vsfft_delay;
    psk_cmplx vsfft_out[11];
    int vprev1;
    int vprev2;
    double maxamp;
    int txbit_count;
    unsigned int txbit_sym;
    int xxxbit_count;
    unsigned int xxxbit_sym;
    int pend_start;
    int pend_stop;
    double txbuf[2048];
    char *rx_out;
    int rx_cap;
    int rx_n;
    int rx_trunc;
    float *tx_out;
    int tx_cap;
    int tx_n;
    int tx_trunc;
};

void fldi_psk_default_config(fldi_psk_config_t *cfg)
{
    cfg->variant = FLDI_PSK_PSK31;
    cfg->center_hz = 1500.0f;
    cfg->reverse = 0;
    cfg->txlevel_db = -3.0f;
    cfg->squelch_on = 0;
    cfg->squelch_level = 50.0;
    cfg->afc_on = 1;
}

int fldi_psk_native_rate(fldi_psk_variant_t variant)
{
    if (variant < 0 || variant >= FLDI_PSK_VARIANT_COUNT)
        return -1;
    return psk_modes[variant].samplerate;
}

static double psk_clamp_center(double freq, double bandwidth)
{
    double lo = 0.0 + bandwidth / 2.0;
    double hi = 3000.0 - bandwidth / 2.0;

    if (freq > hi)
        return hi;
    if (freq < lo)
        return lo;
    return freq;
}

static void psk_vsfft_free(fldi_psk_t *m)
{
    free(m->vsfft_vrot);
    free(m->vsfft_bins);
    free(m->vsfft_delay);
    m->vsfft_vrot = NULL;
    m->vsfft_bins = NULL;
    m->vsfft_delay = NULL;
    m->has_vsfft = 0;
}

static int psk_vsfft_init(fldi_psk_t *m, int len, int first,
    int last)
{
    double phi = 0.0;
    double tau = 2.0 * M_PI / len;
    int i;

    m->vsfft_vrot = (psk_cmplx *)malloc(
        (size_t)len * sizeof(psk_cmplx));
    m->vsfft_bins = (psk_cmplx *)malloc(
        (size_t)len * sizeof(psk_cmplx));
    m->vsfft_delay = (psk_cmplx *)malloc(
        (size_t)len * sizeof(psk_cmplx));
    if (m->vsfft_vrot == NULL || m->vsfft_bins == NULL ||
        m->vsfft_delay == NULL) {
        psk_vsfft_free(m);
        return -1;
    }
    m->vsfft_len = len;
    m->vsfft_first = first;
    m->vsfft_last = last;
    m->vsfft_ptr = 0;
    m->vsfft_k2 = 1.0;
    for (i = 0; i < len; i++) {
        m->vsfft_vrot[i].re = (double)(PSK_VK1 * cos(phi));
        m->vsfft_vrot[i].im = (double)(PSK_VK1 * sin(phi));
        phi += tau;
        m->vsfft_delay[i].re = 0.0;
        m->vsfft_delay[i].im = 0.0;
        m->vsfft_bins[i].re = 0.0;
        m->vsfft_bins[i].im = 0.0;
        m->vsfft_k2 = (double)(m->vsfft_k2 * PSK_VK1);
    }
    m->vsfft_count = 0;
    m->has_vsfft = 1;
    return 0;
}

static void psk_vsfft_reset(fldi_psk_t *m)
{
    int i;

    for (i = 0; i < m->vsfft_len; i++) {
        m->vsfft_delay[i].re = 0.0;
        m->vsfft_delay[i].im = 0.0;
        m->vsfft_bins[i].re = 0.0;
        m->vsfft_bins[i].im = 0.0;
    }
    m->vsfft_count = 0;
}

static void psk_vsfft_run(fldi_psk_t *m, psk_cmplx in)
{
    psk_cmplx *de = &m->vsfft_delay[m->vsfft_ptr];
    psk_cmplx z;
    int oi = 0;
    int i;

    z.re = in.re - m->vsfft_k2 * de->re;
    z.im = in.im - m->vsfft_k2 * de->im;
    de->re = in.re;
    de->im = in.im;
    m->vsfft_ptr++;
    if (m->vsfft_ptr >= m->vsfft_len)
        m->vsfft_ptr = 0;
    for (i = m->vsfft_first; i < m->vsfft_last; i++) {
        psk_cmplx *bins = &m->vsfft_bins[i];
        psk_cmplx *vrot = &m->vsfft_vrot[i];
        psk_cmplx bv;
        psk_cmplx zv;

        bv.re = bins->re * vrot->re - bins->im * vrot->im;
        bv.im = bins->re * vrot->im + bins->im * vrot->re;
        zv.re = z.re * vrot->re - z.im * vrot->im;
        zv.im = z.re * vrot->im + z.im * vrot->re;
        bins->re = bv.re + zv.re;
        bins->im = bv.im + zv.im;
        m->vsfft_out[oi++] = *bins;
    }
    if (m->vsfft_count < m->vsfft_len)
        m->vsfft_count++;
}

static void psk_free_parts(fldi_psk_t *m)
{
    int i;

    for (i = 0; i < PSK_MAX_CARRIERS; i++) {
        psk_fir_free(&m->fir1[i]);
        psk_fir_free(&m->fir2[i]);
    }
    psk_vsfft_free(m);
    if (m->has_enc)
        psk_encoder_free(&m->enc);
    if (m->has_dec)
        psk_viterbi_free(&m->dec);
    if (m->has_dec2)
        psk_viterbi_free(&m->dec2);
    if (m->has_txinlv)
        psk_interleave_free(&m->txinlv);
    if (m->has_rxinlv)
        psk_interleave_free(&m->rxinlv);
    if (m->has_rxinlv2)
        psk_interleave_free(&m->rxinlv2);
    free(m->tx_shape);
    m->tx_shape = NULL;
    m->has_enc = 0;
    m->has_dec = 0;
    m->has_dec2 = 0;
    m->has_txinlv = 0;
    m->has_rxinlv = 0;
    m->has_rxinlv2 = 0;
}

static int psk_build(fldi_psk_t *m, const fldi_psk_config_t *cfg)
{
    const psk_mode_def *def = &psk_modes[cfg->variant];
    double fir1c[PSK_FIRLEN + 1];
    double fir2c[PSK_FIRLEN + 1];
    double center;
    int i;

    m->def = def;
    if (def->qpsk || def->xpsk)
        m->symbits = 2;
    else if (def->psk8)
        m->symbits = 3;
    else
        m->symbits = 1;
    m->dcdbits = def->dcdbits;
    m->sc_bw = (double)(def->samplerate / def->symbollen);
    m->inter_carrier = def->separation * m->sc_bw;
    m->bandwidth = m->sc_bw *
        (1.0 + def->separation * (def->numcarriers - 1));
    if (def->ofdm_center != 0.0)
        center = def->ofdm_center;
    else
        center = cfg->center_hz;
    m->frequency = psk_clamp_center(center, m->bandwidth);
    m->tx_mult = pow(10.0, cfg->txlevel_db / 20.0);
    if (m->tx_mult > 0.95)
        m->tx_mult = 0.95;
    m->reverse = cfg->reverse != 0;
    m->squelch_on = cfg->squelch_on != 0;
    m->squelch_level = cfg->squelch_level;
    m->afc_on = cfg->afc_on != 0;
    if (def->fir_pskcore) {
        psk_raisedcosfilt(fir1c, PSK_FIRLEN);
        for (i = 0; i <= PSK_FIRLEN; i++)
            fir2c[i] = pskcore_filter[i];
        for (i = 0; i < def->numcarriers; i++) {
            if (psk_fir_init(&m->fir1[i], PSK_FIRLEN + 1,
                    def->symbollen > 15 ? def->symbollen / 16 : 1,
                    fir1c) != 0)
                goto fail;
            if (psk_fir_init(&m->fir2[i], PSK_FIRLEN + 1, 1,
                    fir2c) != 0)
                goto fail;
        }
    } else {
        psk_wsincfilt(fir1c, 1.0 / def->symbollen, PSK_FIRLEN);
        psk_wsincfilt(fir2c, 1.0 / 16.0, PSK_FIRLEN);
        for (i = 0; i < def->numcarriers; i++) {
            if (psk_fir_init(&m->fir1[i], PSK_FIRLEN,
                    def->symbollen > 15 ? def->symbollen / 16 : 1,
                    fir1c) != 0)
                goto fail;
            if (psk_fir_init(&m->fir2[i], PSK_FIRLEN, 1,
                    fir2c) != 0)
                goto fail;
        }
    }
    if (def->has_enc) {
        if (psk_encoder_init(&m->enc, def->vk, def->vpoly1,
                def->vpoly2) != 0)
            goto fail;
        m->has_enc = 1;
        if (psk_viterbi_init(&m->dec, def->vk, def->vpoly1,
                def->vpoly2, def->vchunk, def->vtraceback) != 0)
            goto fail;
        m->has_dec = 1;
        if (def->has_dec2) {
            if (psk_viterbi_init(&m->dec2, def->vk, def->vpoly1,
                    def->vpoly2, def->vchunk,
                    def->vtraceback) != 0)
                goto fail;
            m->has_dec2 = 1;
        }
    }
    if (def->has_txinlv) {
        if (psk_interleave_init(&m->txinlv, 2, def->idepth, 1) != 0)
            goto fail;
        m->has_txinlv = 1;
    }
    if (def->has_rxinlv) {
        if (psk_interleave_init(&m->rxinlv, 2, def->idepth, 0) != 0)
            goto fail;
        m->has_rxinlv = 1;
        if (def->has_dec2 && !def->xpsk &&
            !(def->psk8 && def->puncturing)) {
            if (psk_interleave_init(&m->rxinlv2, 2, def->idepth,
                    0) != 0)
                goto fail;
            m->has_rxinlv2 = 1;
        }
    }
    m->tx_shape = (double *)malloc(
        (size_t)def->symbollen * sizeof(double));
    if (m->tx_shape == NULL)
        goto fail;
    for (i = 0; i < def->symbollen; i++) {
        double sym_ph = i * M_PI / def->symbollen;

        m->tx_shape[i] = 0.5 * cos(sym_ph) + 0.5;
    }
    if (def->vestigial && def->numcarriers > 1) {
        int size = def->samplerate == 16000 ? 16384 : 8192;
        int bin = (int)(m->sc_bw * size / def->samplerate);

        if (psk_vsfft_init(m, size, bin - 5, bin + 6) != 0)
            goto fail;
        for (i = 0; i < 11; i++) {
            m->vsfft_out[i].re = 0.0;
            m->vsfft_out[i].im = 0.0;
        }
    }
    for (i = 0; i < 16; i++)
        m->syncbuf[i] = 0.0;
    m->averageamp = 0.0;
    m->dcdoffcounter = 0;
    m->lastphase8 = 0.0;
    m->lastphasex = 0.0;
    m->vprev1 = -1;
    m->vprev2 = -2;
    m->txbit_count = 0;
    m->txbit_sym = 0;
    m->xxxbit_count = 0;
    m->xxxbit_sym = 0;
    return 0;

fail:
    psk_free_parts(m);
    return -1;
}

static void psk_rx_reset_state(fldi_psk_t *m)
{
    const psk_mode_def *def = m->def;
    int i;

    for (i = 0; i < def->numcarriers; i++) {
        m->phaseacc[i] = 0.0;
        m->prevsymbol[i].re = 1.0;
        m->prevsymbol[i].im = 0.0;
    }
    m->quality.re = 0.0;
    m->quality.im = 0.0;
    if (def->pskr || def->xpsk || def->psk8) {
        m->shreg = 1;
        m->shreg2 = 1;
    } else {
        m->shreg = 0;
        m->shreg2 = 0;
    }
    m->dcdshreg = 0;
    m->dcd = 0;
    m->bitclk = 0.0;
    m->freqerr = 0.0;
    m->afcmetric = 0.0;
    m->rxbitstate = 0;
    m->fecmet = 0.0;
    m->fecmet2 = 0.0;
    if (m->has_rxinlv)
        psk_interleave_flush(&m->rxinlv);
    if (m->has_rxinlv2)
        psk_interleave_flush(&m->rxinlv2);
}

void fldi_psk_reset_rx(fldi_psk_t *m)
{
    if (m == NULL)
        return;
    psk_rx_reset_state(m);
}

fldi_psk_t *fldi_psk_alloc(const fldi_psk_config_t *cfg)
{
    fldi_psk_config_t defcfg;
    fldi_psk_t *m;

    if (cfg == NULL) {
        fldi_psk_default_config(&defcfg);
        cfg = &defcfg;
    }
    if (cfg->variant < 0 || cfg->variant >= FLDI_PSK_VARIANT_COUNT)
        return NULL;
    m = (fldi_psk_t *)calloc(1, sizeof(*m));
    if (m == NULL)
        return NULL;
    m->cfg = *cfg;
    if (psk_build(m, cfg) != 0) {
        free(m);
        return NULL;
    }
    psk_rx_reset_state(m);
    return m;
}

void fldi_psk_free(fldi_psk_t *m)
{
    if (m == NULL)
        return;
    psk_free_parts(m);
    free(m);
}

int fldi_psk_apply_config(fldi_psk_t *m,
    const fldi_psk_config_t *cfg)
{
    fldi_psk_config_t defcfg;

    if (m == NULL || cfg == NULL)
        return -1;
    if (cfg->variant < 0 || cfg->variant >= FLDI_PSK_VARIANT_COUNT)
        return -1;
    defcfg = *cfg;
    psk_free_parts(m);
    if (psk_build(m, &defcfg) != 0)
        return -1;
    m->cfg = defcfg;
    psk_rx_reset_state(m);
    return 0;
}

static void psk_put_rx(fldi_psk_t *m, int c)
{
    if (m->rx_out == NULL)
        return;
    if (m->rx_n < m->rx_cap)
        m->rx_out[m->rx_n++] = (char)c;
    else
        m->rx_trunc = 1;
}

static void psk_rx_bit(fldi_psk_t *m, int bit)
{
    const psk_mode_def *def = m->def;
    int c;

    m->shreg = (m->shreg << 1) | (bit ? 1U : 0U);
    if (def->pskr || def->xpsk || def->psk8) {
        if ((m->shreg & 7U) == 1U) {
            c = psk_mfsk_varidec(m->shreg >> 1);
            if (m->fecmet >= m->fecmet2 || def->disablefec) {
                if (c != -1 && c != 0 && m->dcd)
                    psk_put_rx(m, c);
            }
            m->shreg = 1;
        }
    } else {
        if ((m->shreg & 3U) == 0U) {
            c = psk_varidec(m->shreg >> 2);
            if (c != -1 && m->dcd)
                psk_put_rx(m, c);
            m->shreg = 0;
        }
    }
}

static void psk_rx_bit2(fldi_psk_t *m, int bit)
{
    const psk_mode_def *def = m->def;
    int c;

    m->shreg2 = (m->shreg2 << 1) | (bit ? 1U : 0U);
    if ((m->shreg2 & 7U) == 1U) {
        c = psk_mfsk_varidec(m->shreg2 >> 1);
        if (m->fecmet < m->fecmet2 || def->disablefec) {
            if (c != -1 && c != 0 && m->dcd)
                psk_put_rx(m, c);
        }
        m->shreg2 = 1;
    }
}

static void psk_rx_qpsk(fldi_psk_t *m, int bits)
{
    unsigned char sym[2];
    int c;

    if (m->def->qpsk && !m->reverse)
        bits = (4 - bits) & 3;
    sym[0] = (bits & 1) ? 255 : 0;
    sym[1] = (bits & 2) ? 0 : 255;
    c = psk_viterbi_decode(&m->dec, sym, NULL);
    if (c != -1) {
        psk_rx_bit(m, c & 0x80);
        psk_rx_bit(m, c & 0x40);
        psk_rx_bit(m, c & 0x20);
        psk_rx_bit(m, c & 0x10);
        psk_rx_bit(m, c & 0x08);
        psk_rx_bit(m, c & 0x04);
        psk_rx_bit(m, c & 0x02);
        psk_rx_bit(m, c & 0x01);
    }
}

static void psk_rx_pskr(fldi_psk_t *m, unsigned char symbol)
{
    const psk_mode_def *def = m->def;
    unsigned char twosym[2];
    unsigned char tempc;
    int met;
    int c;

    m->symbolpair[1] = m->symbolpair[0];
    m->symbolpair[0] = symbol;
    if (m->rxbitstate == 0) {
        m->rxbitstate++;
        if (def->xpsk || (def->psk8 && def->puncturing)) {
            m->fecmet2 = -9999.0;
            return;
        }
        twosym[0] = m->symbolpair[0];
        twosym[1] = m->symbolpair[1];
        if (m->cfg.variant != FLDI_PSK_PSK63F)
            psk_interleave_symbols(&m->rxinlv2, twosym);
        tempc = twosym[1];
        twosym[1] = twosym[0];
        twosym[0] = tempc;
        c = psk_viterbi_decode(&m->dec2, twosym, &met);
        if (c != -1) {
            m->fecmet2 = psk_decayavg(m->fecmet2, met, 20);
            psk_rx_bit2(m, c & 0x08);
            psk_rx_bit2(m, c & 0x04);
            psk_rx_bit2(m, c & 0x02);
            psk_rx_bit2(m, c & 0x01);
        }
    } else {
        m->rxbitstate = 0;
        twosym[0] = m->symbolpair[0];
        twosym[1] = m->symbolpair[1];
        if (m->cfg.variant != FLDI_PSK_PSK63F)
            psk_interleave_symbols(&m->rxinlv, twosym);
        tempc = twosym[1];
        twosym[1] = twosym[0];
        twosym[0] = tempc;
        c = psk_viterbi_decode(&m->dec, twosym, &met);
        if (c != -1) {
            m->fecmet = psk_decayavg(m->fecmet, met, 20);
            psk_rx_bit(m, c & 0x08);
            psk_rx_bit(m, c & 0x04);
            psk_rx_bit(m, c & 0x02);
            psk_rx_bit(m, c & 0x01);
        }
    }
}

static void psk_vestigial_afc(fldi_psk_t *m)
{
    double avg = 0;
    double max = 0;
    int i = -1;
    int k;
    int prevdiff;

    if (!m->def->vestigial)
        return;
    if (!m->has_vsfft)
        return;
    if (m->vsfft_count < m->vsfft_len)
        return;
    for (i = 0; i < 11; i++)
        avg += hypot(m->vsfft_out[i].re, m->vsfft_out[i].im);
    avg /= 11.0;
    if (avg == 0.0) {
        psk_vsfft_reset(m);
        return;
    }
    for (k = 0; k < 11; k++) {
        if (hypot(m->vsfft_out[k].re, m->vsfft_out[k].im) > max) {
            max = hypot(m->vsfft_out[k].re, m->vsfft_out[k].im);
            i = k;
        }
    }
    prevdiff = m->vprev1 - m->vprev2;
    if (prevdiff < 0)
        prevdiff = -prevdiff;
    if (i != m->vprev1 || prevdiff > 1) {
        m->vprev2 = m->vprev1;
        m->vprev1 = i;
        psk_vsfft_reset(m);
        return;
    }
    if (i < 11 && i > -1) {
        if (i != 5) {
            m->frequency -= 1.0 * (i - 5) * m->def->samplerate /
                m->vsfft_len;
            m->frequency = psk_clamp_center(m->frequency,
                m->bandwidth);
        }
    }
    m->vprev2 = m->vprev1;
    m->vprev1 = i;
    psk_vsfft_reset(m);
}

static void psk_phaseafc(fldi_psk_t *m)
{
    double error;

    if (m->def->vestigial) {
        psk_vestigial_afc(m);
        return;
    }
    if (m->afcmetric < 0.05 ||
        m->cfg.variant == FLDI_PSK_PSK500 ||
        m->cfg.variant == FLDI_PSK_QPSK500 ||
        m->def->numcarriers > 1)
        return;
    error = m->phase - m->bits * M_PI / 2.0;
    if (error < -M_PI / 2.0 || error > M_PI / 2.0)
        return;
    error *= m->def->samplerate / (PSK_TWOPI * m->def->symbollen);
    if (fabs(error) < m->sc_bw) {
        m->freqerr = error / m->dcdbits;
        m->frequency -= m->freqerr;
        m->frequency = psk_clamp_center(m->frequency, m->bandwidth);
    }
}

static void psk_afc(fldi_psk_t *m)
{
    if (m->def->vestigial && m->def->numcarriers > 1) {
        psk_vestigial_afc(m);
        return;
    }
    if (!m->afc_on)
        return;
    if (m->dcd)
        psk_phaseafc(m);
}

static void psk_rx_symbol(fldi_psk_t *m, psk_cmplx symbol, int car)
{
    const psk_mode_def *def = m->def;
    int n;
    unsigned char softbit = 0;
    double softangle;
    double softamp;
    double sigamp = symbol.re * symbol.re + symbol.im * symbol.im;
    double decay = PSK_SQLDECAY;
    double attack = PSK_SQLDECAY;
    double cval;
    double sval;
    double alpha;
    double qre;
    double qim;
    int set_dcd;

    m->phase = atan2(
        m->prevsymbol[car].re * symbol.im -
        m->prevsymbol[car].im * symbol.re,
        m->prevsymbol[car].re * symbol.re +
        m->prevsymbol[car].im * symbol.im);
    m->prevsymbol[car] = symbol;
    if (def->disablefec && (def->psk8 || def->xpsk))
        m->phase -= M_PI;
    if (m->phase < 0)
        m->phase += PSK_TWOPI;
    if (def->qpsk) {
        n = 4;
        m->bits = ((int)(m->phase / PSK_PI_2 + 0.5)) & (n - 1);
    } else if (def->xpsk) {
        n = 4;
        m->bits = ((int)(m->phase / PSK_PI_2)) & (n - 1);
    } else if (def->psk8) {
        n = 8;
        m->bits = ((int)(m->phase / (M_PI / 4.0) + 0.5)) & (n - 1);
    } else {
        n = 2;
        m->bits = (((int)(m->phase / M_PI + 0.5)) & (n - 1)) << 1;
        m->averageamp = psk_decayavg(m->averageamp, sigamp,
            PSK_SQLDECAY);
        if (sigamp > 0 && m->averageamp > 0) {
            if (sigamp > m->averageamp) {
                softamp = psk_clamp(sqrt(sigamp / m->averageamp),
                    1.0, 1e6);
            } else {
                softamp = psk_clamp(sqrt(m->averageamp / sigamp),
                    1.0, 1e6);
            }
        } else {
            softamp = 2;
        }
        alpha = m->phase / M_PI;
        if (alpha > 1.0)
            alpha = 2.0 - alpha;
        softangle = 127.0 - 255.0 * alpha;
        softbit = (unsigned char)((softangle /
            (1.0 + softamp / 2.0)) + 128);
    }
    cval = cos(n * m->phase);
    sval = sin(n * m->phase);
    if (def->psk8) {
        attack *= 2;
        decay *= 4;
    }
    if (def->pskr) {
        decay *= 10;
        m->quality.re = psk_decayavg(m->quality.re, cval, (int)decay);
        m->quality.im = psk_decayavg(m->quality.im, sval, (int)decay);
    } else {
        qre = psk_decayavg(m->quality.re, cval,
            cval > m->quality.re ? (int)attack : (int)decay);
        qim = psk_decayavg(m->quality.im, sval,
            sval > m->quality.re ? (int)attack : (int)decay);
        m->quality.re = qre;
        m->quality.im = qim;
    }
    m->metric = 100.0 *
        (m->quality.re * m->quality.re +
        m->quality.im * m->quality.im);
    if (def->pskr && m->averageamp < 3e-5)
        m->metric = 0;
    if (m->metric > 100)
        m->metric = 100;
    m->afcmetric = psk_decayavg(m->afcmetric,
        m->quality.re * m->quality.re +
        m->quality.im * m->quality.im, 50);
    m->dcdshreg = (m->dcdshreg << (m->symbits + 1)) |
        (unsigned int)m->bits;
    set_dcd = -1;
    switch (m->dcdshreg) {
    case 0xAAAAAAAAU:
        if (def->xpsk || def->psk8)
            break;
        if (def->pskr)
            break;
        set_dcd = 1;
        break;
    case 0x0A0A0A0AU:
    case 0x28282828U:
    case 0xA0A0A0A0U:
    case 0x82828282U:
        if (!def->pskr)
            break;
        set_dcd = 1;
        break;
    case 0x92492492U:
        if (def->qpsk)
            break;
        if (!def->xpsk)
            break;
        if (!def->disablefec)
            break;
        set_dcd = 0;
        break;
    case 0x44444444U:
        if (!def->psk8)
            break;
        if (!def->disablefec)
            break;
        set_dcd = 0;
        break;
    case 0x00000000U:
        if (def->pskr)
            break;
        if (def->psk8 || def->xpsk) {
            set_dcd = 1;
            break;
        }
        set_dcd = 0;
        break;
    default:
        if (m->metric > m->squelch_level || !m->squelch_on) {
            m->dcd = 1;
        } else if (!def->ofdm_fec) {
            m->dcd = 0;
        }
        m->dcdoffcounter -= 1;
        if (m->dcdoffcounter < 0)
            m->dcdoffcounter = 0;
        break;
    }
    if (set_dcd == 1) {
        m->dcdoffcounter = 0;
        m->dcd = 1;
        m->quality.re = 1.0;
        m->quality.im = 0.0;
    } else if (set_dcd == 0) {
        if (++m->dcdoffcounter > 5) {
            m->dcdoffcounter = 0;
            m->dcd = 0;
            m->quality.re = 0.0;
            m->quality.im = 0.0;
        }
    }
    if (def->pskr) {
        psk_rx_pskr(m, softbit);
    } else if (m->dcd) {
        if (!def->disablefec && (def->psk8 || def->xpsk)) {
            if (def->psk8) {
                int softpuncture = 0;
                double phasequality = fabs(cos(n / 2 * m->phase));
                int soft_qualityerror;
                int bitindex;
                int i;

                phasequality = (phasequality + m->lastphase8) / 2;
                m->lastphase8 = phasequality;
                soft_qualityerror =
                    (int)(128 - (128 * phasequality));
                if (soft_qualityerror > 255 - 25)
                    softpuncture = 1;
                else if (soft_qualityerror < 128 / 3)
                    soft_qualityerror = 0;
                else if (soft_qualityerror > 128 - (128 / 8))
                    softpuncture = 1;
                else
                    soft_qualityerror /= 2;
                if (softpuncture) {
                    for (i = 0; i < m->symbits; i++)
                        psk_rx_pskr(m, 128);
                } else {
                    bitindex = m->bits;
                    for (i = m->symbits - 1; i >= 0; i--) {
                        if (psk_gray8_soft[bitindex][i] > 128)
                            psk_rx_pskr(m, (unsigned char)
                                (psk_gray8_soft[bitindex][i] -
                                soft_qualityerror));
                        else
                            psk_rx_pskr(m, (unsigned char)
                                (psk_gray8_soft[bitindex][i] +
                                soft_qualityerror));
                    }
                }
            } else {
                int softpuncture = 0;
                double phasequality = fabs(cos(n / 2 * m->phase));
                int soft_qualityerror;
                int bitindex;
                int i;

                phasequality = (phasequality + m->lastphasex) / 2;
                m->lastphasex = phasequality;
                soft_qualityerror = (int)(128 * phasequality);
                if (soft_qualityerror > 255 - 12)
                    softpuncture = 1;
                else if (soft_qualityerror < 128 / 3)
                    soft_qualityerror = 0;
                else if (soft_qualityerror > 128 - (128 / 8))
                    softpuncture = 1;
                else
                    soft_qualityerror /= 2;
                if (softpuncture) {
                    for (i = 0; i < m->symbits; i++)
                        psk_rx_pskr(m, 128);
                } else {
                    bitindex = m->bits;
                    for (i = m->symbits - 1; i >= 0; i--) {
                        if (psk_grayx_soft[bitindex][i] > 128)
                            psk_rx_pskr(m, (unsigned char)
                                (psk_grayx_soft[bitindex][i] -
                                soft_qualityerror));
                        else
                            psk_rx_pskr(m, (unsigned char)
                                (psk_grayx_soft[bitindex][i] +
                                soft_qualityerror));
                    }
                }
            }
            if (def->puncturing)
                psk_rx_pskr(m, 128);
        } else if (def->psk8 || def->xpsk) {
            int bitmask = 1;
            int i;

            for (i = 0; i < m->symbits; i++) {
                psk_rx_bit(m, m->bits & bitmask);
                bitmask = bitmask << 1;
            }
        } else if (def->qpsk) {
            psk_rx_qpsk(m, m->bits);
        } else {
            psk_rx_bit(m, !m->bits);
        }
    }
}

int fldi_psk_rx_feed(fldi_psk_t *m, const float *samples,
    int n, char *out, int cap)
{
    double delta[PSK_MAX_CARRIERS];
    double frequencies[PSK_MAX_CARRIERS];
    psk_cmplx z2[PSK_MAX_CARRIERS];
    int can_rx_symbol = 0;
    int car;
    int pos = 0;

    if (m == NULL || samples == NULL || n < 0)
        return -1;
    if (n > 0 && (out == NULL || cap < 0))
        return -1;
    m->rx_out = out;
    m->rx_cap = cap;
    m->rx_n = 0;
    m->rx_trunc = 0;
    frequencies[0] = m->frequency +
        ((-1 * m->def->numcarriers) + 1) * m->inter_carrier / 2;
    delta[0] = PSK_TWOPI * frequencies[0] / m->def->samplerate;
    for (car = 1; car < m->def->numcarriers; car++) {
        frequencies[car] = frequencies[car - 1] + m->inter_carrier;
        delta[car] = PSK_TWOPI * frequencies[car] /
            m->def->samplerate;
    }
    while (pos < n) {
        double buf = samples[pos];

        for (car = 0; car < m->def->numcarriers; car++) {
            psk_cmplx z;

            z.re = buf * cos(m->phaseacc[car]);
            z.im = buf * sin(m->phaseacc[car]);
            if (m->has_vsfft && car == 0)
                psk_vsfft_run(m, z);
            m->phaseacc[car] += delta[car];
            if (m->phaseacc[car] > PSK_TWOPI)
                m->phaseacc[car] -= PSK_TWOPI;
            if (psk_fir_run(&m->fir1[car], z, &z)) {
                psk_fir_run(&m->fir2[car], z, &z2[car]);
                if (car == m->def->numcarriers - 1) {
                    int idx = (int)m->bitclk;
                    double sum = 0.0;
                    double ampsum = 0.0;
                    double bitsteps = m->def->symbollen >= 16 ?
                        16 : m->def->symbollen;
                    int symsteps = (int)(bitsteps / 2);
                    int ii;
                    int i;

                    for (ii = 0; ii < m->def->numcarriers; ii++)
                        sum += hypot(z2[ii].re, z2[ii].im) /
                            m->def->numcarriers;
                    m->syncbuf[idx] = 0.8 * m->syncbuf[idx] +
                        0.2 * sum;
                    sum = 0.0;
                    for (i = 0; i < symsteps; i++) {
                        sum += m->syncbuf[i] -
                            m->syncbuf[i + symsteps];
                        ampsum += m->syncbuf[i] +
                            m->syncbuf[i + symsteps];
                    }
                    sum = ampsum == 0 ? 0 : sum / ampsum;
                    m->bitclk -= sum / (5.0 * 16 / bitsteps);
                    m->bitclk += 1;
                    if (m->bitclk < 0)
                        m->bitclk += bitsteps;
                    if (m->bitclk >= bitsteps) {
                        m->bitclk -= bitsteps;
                        can_rx_symbol = 1;
                        psk_afc(m);
                    }
                }
            }
        }
        if (can_rx_symbol) {
            for (car = 0; car < m->def->numcarriers; car++)
                psk_rx_symbol(m, z2[car], car);
            can_rx_symbol = 0;
        }
        pos++;
    }
    m->rx_out = NULL;
    if (m->rx_trunc)
        return -2;
    return m->rx_n;
}

int fldi_psk_rx_max_chars(const fldi_psk_t *m, int n)
{
    if (m == NULL || n < 0)
        return -1;
    return n / m->def->symbollen * m->def->numcarriers + 16;
}

static void psk_tx_emit(fldi_psk_t *m, const double *buf, int len)
{
    int num = len / 2;
    int i;

    if (m->pend_start) {
        for (i = 0; i < num; i++)
            m->txbuf[i] = buf[i] *
                0.5 * (1.0 - cos(M_PI * i / num));
        for (i = num; i < len; i++)
            m->txbuf[i] = buf[i];
        m->pend_start = 0;
    } else {
        for (i = 0; i < len; i++)
            m->txbuf[i] = buf[i];
    }
    if (m->pend_stop) {
        for (i = 0; i < num; i++)
            m->txbuf[len - i - 1] *= 0.5 *
                (1.0 - cos(M_PI * i / num));
        m->pend_stop = 0;
    }
    for (i = 0; i < len; i++) {
        double v = m->txbuf[i] * m->tx_mult;

        if (v > 0.95)
            v = 0.95;
        if (v < -0.95)
            v = -0.95;
        if (m->tx_out != NULL) {
            if (m->tx_n < m->tx_cap)
                m->tx_out[m->tx_n++] = (float)v;
            else
                m->tx_trunc = 1;
        }
    }
}

static void psk_tx_carriers(fldi_psk_t *m)
{
    const psk_mode_def *def = m->def;
    double delta[PSK_MAX_CARRIERS];
    double frequencies[PSK_MAX_CARRIERS];
    double out[256];
    int car;

    frequencies[0] = m->frequency +
        ((-1 * def->numcarriers) + 1) * m->inter_carrier / 2;
    delta[0] = PSK_TWOPI * frequencies[0] / def->samplerate;
    for (car = 1; car < def->numcarriers; car++) {
        frequencies[car] = frequencies[car - 1] + m->inter_carrier;
        delta[car] = PSK_TWOPI * frequencies[car] / def->samplerate;
    }
    for (car = 0; car < def->numcarriers; car++) {
        int sym = m->txsymbols[car];
        psk_cmplx symbol;
        int i;

        if (def->xpsk && !def->disablefec && !m->tx_nofec) {
            const psk_cmplx *g = &psk_grayx_pos[sym & 3];

            symbol.re = m->prevsymbol[car].re * g->re -
                m->prevsymbol[car].im * g->im;
            symbol.im = m->prevsymbol[car].re * g->im +
                m->prevsymbol[car].im * g->re;
        } else if (def->psk8 && !def->disablefec && !m->tx_nofec) {
            const psk_cmplx *g = &psk_gray8_pos[sym & 7];

            symbol.re = m->prevsymbol[car].re * g->re -
                m->prevsymbol[car].im * g->im;
            symbol.im = m->prevsymbol[car].re * g->im +
                m->prevsymbol[car].im * g->re;
        } else {
            const psk_cmplx *g;

            if (def->xpsk) {
                sym = sym * 4 + 2;
            } else if (def->psk8) {
                sym *= 2;
            } else {
                if (def->qpsk && !m->reverse)
                    sym = (4 - sym) & 3;
                sym *= 4;
            }
            g = &psk_sym_vec_pos[sym & 0xF];
            symbol.re = m->prevsymbol[car].re * g->re -
                m->prevsymbol[car].im * g->im;
            symbol.im = m->prevsymbol[car].re * g->im +
                m->prevsymbol[car].im * g->re;
        }
        for (i = 0; i < def->symbollen; i++) {
            double shapeA = m->tx_shape[i];
            double shapeB = 1.0 - shapeA;
            double ival = shapeA * m->prevsymbol[car].re +
                shapeB * symbol.re;
            double qval = shapeA * m->prevsymbol[car].im +
                shapeB * symbol.im;
            double v = (ival * cos(m->phaseacc[car]) +
                qval * sin(m->phaseacc[car])) / def->numcarriers;

            if (car != 0)
                out[i] += v;
            else
                out[i] = v;
            m->phaseacc[car] += delta[car];
            if (m->phaseacc[car] > PSK_TWOPI)
                m->phaseacc[car] -= PSK_TWOPI;
        }
        m->prevsymbol[car] = symbol;
    }
    m->maxamp = 0;
    for (car = 0; car < def->symbollen; car++)
        if (m->maxamp < fabs(out[car]))
            m->maxamp = fabs(out[car]);
    if (m->maxamp) {
        for (car = 0; car < def->symbollen; car++)
            out[car] /= m->maxamp;
    }
    psk_tx_emit(m, out, def->symbollen);
}

static void psk_tx_symbol(fldi_psk_t *m, int sym)
{
    m->acc_symbols++;
    m->txsymbols[m->symbols] = sym;
    if (++m->symbols < m->def->numcarriers)
        return;
    psk_tx_carriers(m);
    m->symbols = 0;
}

static void psk_tx_xpsk(fldi_psk_t *m, int bit)
{
    const psk_mode_def *def = m->def;
    int fecbits;

    if ((def->psk8 && def->puncturing) || def->xpsk) {
        if (m->xxxbit_count & 0x1)
            m->xxxbit_count = 0;
    }
    m->bitshreg = (unsigned int)psk_encoder_encode(&m->enc, bit);
    psk_interleave_bits(&m->txinlv, &m->bitshreg);
    fecbits = (int)m->bitshreg;
    if (def->xpsk) {
        m->xxxbit_sym = (unsigned int)fecbits;
        psk_tx_symbol(m, (int)m->xxxbit_sym);
        return;
    }
    if (def->psk8 && def->puncturing) {
        if (m->xxxbit_count == 0) {
            m->xxxbit_sym = (unsigned int)fecbits;
            m->xxxbit_count = 2;
            return;
        }
        if (m->xxxbit_count == 2) {
            m->xxxbit_sym |= ((unsigned int)fecbits & 1U) << 2;
            psk_tx_symbol(m, (int)(m->xxxbit_sym & 7U));
            m->xxxbit_sym = 0;
            m->xxxbit_count = 0;
            return;
        }
        return;
    }
    if (def->psk8) {
        if (m->xxxbit_count == 0) {
            m->xxxbit_sym = (unsigned int)fecbits;
            m->xxxbit_count = 2;
            return;
        }
        if (m->xxxbit_count == 1) {
            m->xxxbit_sym |= ((unsigned int)fecbits & 1U) << 1;
            m->xxxbit_sym |= ((unsigned int)fecbits & 2U) << 1;
            psk_tx_symbol(m, (int)m->xxxbit_sym);
            m->xxxbit_sym = 0;
            m->xxxbit_count = 0;
            return;
        }
        if (m->xxxbit_count == 2) {
            m->xxxbit_sym |= ((unsigned int)fecbits & 1U) << 2;
            psk_tx_symbol(m, (int)m->xxxbit_sym);
            m->xxxbit_sym = 0;
            m->xxxbit_count = 0;
            m->xxxbit_sym |= ((unsigned int)fecbits & 2U) >> 1;
            m->xxxbit_count = 1;
            return;
        }
    }
}

static void psk_tx_bit(fldi_psk_t *m, int bit)
{
    const psk_mode_def *def = m->def;
    unsigned int sym;

    if (def->qpsk) {
        sym = (unsigned int)psk_encoder_encode(&m->enc, bit);
        sym = sym & 3U;
        psk_tx_symbol(m, (int)sym);
    } else if (def->pskr) {
        m->bitshreg = (unsigned int)psk_encoder_encode(&m->enc,
            bit);
        if (m->cfg.variant != FLDI_PSK_PSK63F)
            psk_interleave_bits(&m->txinlv, &m->bitshreg);
        sym = (m->bitshreg & 1U) << 1;
        psk_tx_symbol(m, (int)sym);
        sym = m->bitshreg & 2U;
        psk_tx_symbol(m, (int)sym);
    } else if (def->psk8 || def->xpsk) {
        if (def->disablefec) {
            m->txbit_sym |= (unsigned int)bit <<
                (unsigned int)m->txbit_count++;
            if (m->txbit_count == m->symbits) {
                psk_tx_symbol(m, (int)m->txbit_sym);
                m->txbit_sym = 0;
                m->txbit_count = 0;
            }
        } else {
            psk_tx_xpsk(m, bit);
        }
    } else {
        sym = (unsigned int)bit << 1;
        psk_tx_symbol(m, (int)sym);
    }
}

static void psk_tx_char(fldi_psk_t *m, unsigned char c)
{
    const psk_mode_def *def = m->def;
    const char *code;

    m->char_symbols = m->acc_symbols;
    if (def->pskr || def->xpsk || def->psk8)
        code = psk_mfsk_enc[c];
    else
        code = psk_enc[c];
    while (*code) {
        psk_tx_bit(m, *code - '0');
        code++;
    }
    if (!def->pskr && !def->xpsk && !def->psk8) {
        psk_tx_bit(m, 0);
        psk_tx_bit(m, 0);
    }
    m->char_symbols = m->acc_symbols - m->char_symbols;
}

static void psk_tx_clearbits(fldi_psk_t *m)
{
    m->bitshreg = 0;
    psk_encoder_reset(&m->enc);
    psk_interleave_flush(&m->txinlv);
}

static void psk_tx_flush(fldi_psk_t *m)
{
    const psk_mode_def *def = m->def;
    double zeros[2048];
    int i;

    if (def->pskr) {
        m->ovhd_symbols =
            (def->numcarriers - m->symbols) % def->numcarriers;
        for (i = 0; i < m->ovhd_symbols / 2; i++)
            psk_tx_bit(m, 0);
        for (i = 0; i < m->dcdbits / 2; i++) {
            psk_tx_bit(m, 1);
            if (i == m->dcdbits / 2 - 1)
                m->pend_stop = 1;
            psk_tx_bit(m, 1);
        }
    } else if (def->qpsk) {
        for (i = 0; i < m->dcdbits; i++) {
            if (i == m->dcdbits - 1)
                m->pend_stop = 1;
            psk_tx_bit(m, 0);
        }
    } else if (!def->disablefec && (def->xpsk || def->psk8)) {
        for (i = 0; i < def->flushlength; i++) {
            if (i == def->flushlength - 1)
                m->pend_stop = 1;
            psk_tx_char(m, 0);
        }
    } else if (def->disablefec && (def->xpsk || def->psk8)) {
        int symbol;

        for (i = 0; i < m->symbits; i++) {
            if (i == m->symbits - 1)
                m->pend_stop = 1;
            psk_tx_char(m, 0);
        }
        if (def->psk8)
            symbol = 4;
        else
            symbol = 2;
        for (i = 0; i <= 96; i++) {
            if (i == 95)
                m->pend_stop = 1;
            psk_tx_symbol(m, symbol);
        }
    } else {
        for (i = 0; i < m->dcdbits; i++) {
            if (i == m->dcdbits - 1)
                m->pend_stop = 1;
            psk_tx_symbol(m, 2);
        }
    }
    for (i = 0; i < 2048; i++)
        zeros[i] = 0;
    psk_tx_emit(m, zeros, 2048);
}

static void psk_tx_begin_audio(fldi_psk_t *m)
{
    const psk_mode_def *def = m->def;
    int i;

    if (def->pskr) {
        if (m->cfg.variant != FLDI_PSK_PSK63F)
            psk_tx_clearbits(m);
        m->pend_start = 1;
        m->pend_stop = 0;
        for (i = 0; i < m->preamble / 2; i++) {
            psk_tx_bit(m, 1);
            psk_tx_bit(m, 0);
        }
        while (m->acc_symbols % def->numcarriers)
            psk_tx_bit(m, 0);
        psk_tx_char(m, 0);
        m->preamble = 0;
        return;
    }
    if (def->ofdm_fec) {
        psk_tx_clearbits(m);
        m->pend_start = 1;
        m->pend_stop = 0;
        for (i = 0; i < 5; i++)
            psk_tx_char(m, 0);
        psk_tx_char(m, 10);
        m->preamble = 0;
        return;
    }
    if (def->psk8) {
        if (!def->disablefec)
            psk_tx_clearbits(m);
        if (def->disablefec) {
            m->pend_start = 1;
            m->pend_stop = 0;
            for (i = 0; i < m->preamble; i++)
                psk_tx_symbol(m, 0);
            psk_tx_char(m, 0);
            m->preamble = 0;
            return;
        }
        m->tx_nofec = 1;
        for (i = 0; i < m->preamble / 2; i++)
            psk_tx_symbol(m, 0);
        m->tx_nofec = 0;
        m->pend_start = 1;
        m->pend_stop = 0;
        for (i = 0; i < m->preamble; i += 2) {
            psk_tx_bit(m, 0);
            psk_tx_bit(m, 0);
        }
        psk_tx_char(m, 0);
        m->preamble = 0;
        return;
    }
    m->pend_start = 1;
    m->pend_stop = 0;
    for (i = 0; i < m->preamble; i++)
        psk_tx_symbol(m, 0);
    m->preamble = 0;
}

int fldi_psk_tx_begin(fldi_psk_t *m, float *out, int cap)
{
    const psk_mode_def *def;
    int i;

    if (m == NULL || out == NULL || cap < 0)
        return -1;
    def = m->def;
    for (i = 0; i < def->numcarriers; i++) {
        m->phaseacc[i] = 0;
        m->prevsymbol[i].re = 1.0;
        m->prevsymbol[i].im = 0.0;
    }
    m->preamble = m->dcdbits;
    if (def->pskr || def->xpsk || def->psk8) {
        m->shreg = 1;
        m->shreg2 = 1;
    } else {
        m->shreg = 0;
        m->shreg2 = 0;
    }
    m->bitshreg = 0;
    m->symbols = 0;
    m->acc_symbols = 0;
    m->ovhd_symbols = 0;
    if (def->psk8 && def->puncturing) {
        psk_encoder_reset(&m->enc);
        psk_interleave_flush(&m->txinlv);
    }
    m->maxamp = 0;
    if (def->ofdm_fec) {
        psk_encoder_reset(&m->enc);
        psk_interleave_flush(&m->txinlv);
    }
    m->tx_out = out;
    m->tx_cap = cap;
    m->tx_n = 0;
    m->tx_trunc = 0;
    psk_tx_begin_audio(m);
    m->tx_out = NULL;
    if (m->tx_trunc)
        return -2;
    return m->tx_n;
}

int fldi_psk_tx_putc(fldi_psk_t *m, int c, float *out,
    int cap)
{
    if (m == NULL || out == NULL || cap < 0)
        return -1;
    if (c < 0 || c > 255)
        return -1;
    m->tx_out = out;
    m->tx_cap = cap;
    m->tx_n = 0;
    m->tx_trunc = 0;
    psk_tx_char(m, (unsigned char)c);
    m->tx_out = NULL;
    if (m->tx_trunc)
        return -2;
    return m->tx_n;
}

int fldi_psk_tx_idle(fldi_psk_t *m, float *out, int cap)
{
    const psk_mode_def *def;
    int i;

    if (m == NULL || out == NULL || cap < 0)
        return -1;
    def = m->def;
    m->tx_out = out;
    m->tx_cap = cap;
    m->tx_n = 0;
    m->tx_trunc = 0;
    if (def->pskr || def->xpsk || def->psk8) {
        psk_tx_char(m, 0);
        psk_tx_bit(m, 1);
        for (i = 0; i < 32; i++)
            psk_tx_bit(m, 0);
    } else {
        psk_tx_bit(m, 0);
    }
    m->tx_out = NULL;
    if (m->tx_trunc)
        return -2;
    return m->tx_n;
}

int fldi_psk_tx_end(fldi_psk_t *m, float *out, int cap)
{
    if (m == NULL || out == NULL || cap < 0)
        return -1;
    m->tx_out = out;
    m->tx_cap = cap;
    m->tx_n = 0;
    m->tx_trunc = 0;
    psk_tx_flush(m);
    m->tx_out = NULL;
    if (m->tx_trunc)
        return -2;
    return m->tx_n;
}

int fldi_psk_tx_begin_span(const fldi_psk_t *m)
{
    const psk_mode_def *def;

    if (m == NULL)
        return -1;
    def = m->def;
    if (def->pskr)
        return (def->dcdbits * 2 + 40) * def->symbollen + 256;
    if (def->ofdm_fec)
        return 120 * def->symbollen + 256;
    if (def->psk8 && !def->disablefec)
        return (def->dcdbits * 2 + 60) * def->symbollen + 256;
    if (def->psk8)
        return (def->dcdbits + 20) * def->symbollen + 256;
    return (def->dcdbits + 8) * def->symbollen + 256;
}

int fldi_psk_tx_char_span(const fldi_psk_t *m)
{
    if (m == NULL)
        return -1;
    return 40 * m->def->symbollen + 256;
}

int fldi_psk_tx_idle_span(const fldi_psk_t *m)
{
    if (m == NULL)
        return -1;
    if (m->def->pskr || m->def->xpsk || m->def->psk8)
        return 90 * m->def->symbollen + 256;
    return 2 * m->def->symbollen + 256;
}

int fldi_psk_tx_end_span(const fldi_psk_t *m)
{
    const psk_mode_def *def;

    if (m == NULL)
        return -1;
    def = m->def;
    if (def->pskr)
        return (def->dcdbits * 2 + 8) * def->symbollen + 4096;
    if (def->qpsk)
        return (def->dcdbits + 8) * def->symbollen + 4096;
    if (!def->disablefec && (def->xpsk || def->psk8))
        return def->flushlength * 40 * def->symbollen + 4096;
    if (def->xpsk || def->psk8)
        return 140 * def->symbollen + 4096;
    return (def->dcdbits + 8) * def->symbollen + 4096;
}
