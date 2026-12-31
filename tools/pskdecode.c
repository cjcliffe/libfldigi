/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/psk.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: pskdecode <file.wav> [options]\n"
        "  --mode NAME   psk31, psk63, psk63f, psk125, psk250,\n"
        "                psk500, psk1000, qpsk31, qpsk63, qpsk125,\n"
        "                qpsk250, qpsk500, 8psk125, 8psk250,\n"
        "                8psk500, 8psk1000, 8psk125fl, 8psk250fl,\n"
        "                8psk125f, 8psk250f, 8psk500f, 8psk1000f,\n"
        "                8psk1200f, ofdm-500f, ofdm-750f,\n"
        "                ofdm-2000f, ofdm-2000, ofdm-3500,\n"
        "                psk125r, psk250r, psk500r, psk1000r,\n"
        "                4x-psk63r, 5x-psk63r, 10x-psk63r,\n"
        "                20x-psk63r, 32x-psk63r, 4x-psk125r,\n"
        "                5x-psk125r, 10x-psk125r, 12x-psk125,\n"
        "                12x-psk125r, 16x-psk125r, 2x-psk250r,\n"
        "                3x-psk250r, 5x-psk250r, 6x-psk250,\n"
        "                6x-psk250r, 7x-psk250r, 2x-psk500,\n"
        "                4x-psk500, 2x-psk500r, 3x-psk500r,\n"
        "                4x-psk500r, 2x-psk800, 2x-psk800r,\n"
        "                2x-psk1000, 2x-psk1000r (default psk31)\n"
        "  --center N    center frequency in Hz (default 1500;\n"
        "                OFDM modes use fixed centers)\n"
        "  --reverse     reverse sideband\n"
        "  --sql N       squelch on with metric level N\n"
        "  --no-afc      disable frequency tracking\n");
}

typedef struct {
    const char *name;
    fldi_psk_variant_t variant;
} psk_mode_name;

static const psk_mode_name psk_mode_names[] = {
    { "psk31", FLDI_PSK_PSK31 },
    { "psk63", FLDI_PSK_PSK63 },
    { "psk63f", FLDI_PSK_PSK63F },
    { "psk125", FLDI_PSK_PSK125 },
    { "psk250", FLDI_PSK_PSK250 },
    { "psk500", FLDI_PSK_PSK500 },
    { "psk1000", FLDI_PSK_PSK1000 },
    { "qpsk31", FLDI_PSK_QPSK31 },
    { "qpsk63", FLDI_PSK_QPSK63 },
    { "qpsk125", FLDI_PSK_QPSK125 },
    { "qpsk250", FLDI_PSK_QPSK250 },
    { "qpsk500", FLDI_PSK_QPSK500 },
    { "8psk125", FLDI_PSK_8PSK125 },
    { "8psk250", FLDI_PSK_8PSK250 },
    { "8psk500", FLDI_PSK_8PSK500 },
    { "8psk1000", FLDI_PSK_8PSK1000 },
    { "8psk125fl", FLDI_PSK_8PSK125FL },
    { "8psk250fl", FLDI_PSK_8PSK250FL },
    { "8psk125f", FLDI_PSK_8PSK125F },
    { "8psk250f", FLDI_PSK_8PSK250F },
    { "8psk500f", FLDI_PSK_8PSK500F },
    { "8psk1000f", FLDI_PSK_8PSK1000F },
    { "8psk1200f", FLDI_PSK_8PSK1200F },
    { "ofdm-500f", FLDI_PSK_OFDM_500F },
    { "ofdm-750f", FLDI_PSK_OFDM_750F },
    { "ofdm-2000f", FLDI_PSK_OFDM_2000F },
    { "ofdm-2000", FLDI_PSK_OFDM_2000 },
    { "ofdm-3500", FLDI_PSK_OFDM_3500 },
    { "psk125r", FLDI_PSK_PSK125R },
    { "psk250r", FLDI_PSK_PSK250R },
    { "psk500r", FLDI_PSK_PSK500R },
    { "psk1000r", FLDI_PSK_PSK1000R },
    { "4x-psk63r", FLDI_PSK_4X_PSK63R },
    { "5x-psk63r", FLDI_PSK_5X_PSK63R },
    { "10x-psk63r", FLDI_PSK_10X_PSK63R },
    { "20x-psk63r", FLDI_PSK_20X_PSK63R },
    { "32x-psk63r", FLDI_PSK_32X_PSK63R },
    { "4x-psk125r", FLDI_PSK_4X_PSK125R },
    { "5x-psk125r", FLDI_PSK_5X_PSK125R },
    { "10x-psk125r", FLDI_PSK_10X_PSK125R },
    { "12x-psk125", FLDI_PSK_12X_PSK125 },
    { "12x-psk125r", FLDI_PSK_12X_PSK125R },
    { "16x-psk125r", FLDI_PSK_16X_PSK125R },
    { "2x-psk250r", FLDI_PSK_2X_PSK250R },
    { "3x-psk250r", FLDI_PSK_3X_PSK250R },
    { "5x-psk250r", FLDI_PSK_5X_PSK250R },
    { "6x-psk250", FLDI_PSK_6X_PSK250 },
    { "6x-psk250r", FLDI_PSK_6X_PSK250R },
    { "7x-psk250r", FLDI_PSK_7X_PSK250R },
    { "2x-psk500", FLDI_PSK_2X_PSK500 },
    { "4x-psk500", FLDI_PSK_4X_PSK500 },
    { "2x-psk500r", FLDI_PSK_2X_PSK500R },
    { "3x-psk500r", FLDI_PSK_3X_PSK500R },
    { "4x-psk500r", FLDI_PSK_4X_PSK500R },
    { "2x-psk800", FLDI_PSK_2X_PSK800 },
    { "2x-psk800r", FLDI_PSK_2X_PSK800R },
    { "2x-psk1000", FLDI_PSK_2X_PSK1000 },
    { "2x-psk1000r", FLDI_PSK_2X_PSK1000R }
};

static int parse_mode(const char *s, fldi_psk_variant_t *mode)
{
    size_t i;

    for (i = 0;
        i < sizeof(psk_mode_names) / sizeof(psk_mode_names[0]);
        i++) {
        if (!strcmp(s, psk_mode_names[i].name)) {
            *mode = psk_mode_names[i].variant;
            return 0;
        }
    }
    return -1;
}

int main(int argc, char **argv)
{
    fldi_psk_config_t cfg;
    fldi_psk_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_psk_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            if (parse_mode(argv[++i], &cfg.variant) != 0) {
                usage();
                return 1;
            }
        } else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--sql") && i + 1 < argc) {
            cfg.squelch_on = 1;
            cfg.squelch_level = atof(argv[++i]);
        } else if (!strcmp(argv[i], "--no-afc"))
            cfg.afc_on = 0;
        else {
            usage();
            return 1;
        }
    }
    if (argc < 2) {
        usage();
        return 1;
    }
    if (wav_read_mono(argv[1], &samples, &info) != 0) {
        fprintf(stderr, "pskdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_psk_native_rate(cfg.variant);
    if (info.rate != native) {
        fprintf(stderr, "pskdecode: %s: rate %d, need %d\n",
            argv[1], info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_psk_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "pskdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_psk_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "pskdecode: out of memory\n");
        fldi_psk_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_psk_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "pskdecode: decode failed\n");
        free(text);
        fldi_psk_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_psk_free(m);
    free(samples);
    return 0;
}
