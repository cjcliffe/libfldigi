/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/feld.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: felddecode <file.wav> [options]\n"
        "  --mode NAME   fh, sh, x5, x9, fskh245, fskh245r,\n"
        "                fskh105, fskh105r, h80, h80r\n"
        "                (default fh)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --sql N       squelch on with metric level N\n"
        "Writes grayscale pixels to stdout.\n");
}

typedef struct {
    const char *name;
    fldi_feld_variant_t variant;
    int reverse;
} feld_mode_name;

static const feld_mode_name feld_mode_names[] = {
    { "fh", FLDI_FELD_FH, 0 },
    { "sh", FLDI_FELD_SH, 0 },
    { "x5", FLDI_FELD_X5, 0 },
    { "x9", FLDI_FELD_X9, 0 },
    { "fskh245", FLDI_FELD_FSKH245, 0 },
    { "fskh245r", FLDI_FELD_FSKH245, 1 },
    { "fskh105", FLDI_FELD_FSKH105, 0 },
    { "fskh105r", FLDI_FELD_FSKH105, 1 },
    { "h80", FLDI_FELD_H80, 0 },
    { "h80r", FLDI_FELD_H80, 1 }
};

static int parse_mode(const char *s, fldi_feld_config_t *cfg)
{
    size_t i;

    for (i = 0;
        i < sizeof(feld_mode_names) /
            sizeof(feld_mode_names[0]);
        i++) {
        if (!strcmp(s, feld_mode_names[i].name)) {
            cfg->variant = feld_mode_names[i].variant;
            cfg->reverse = feld_mode_names[i].reverse;
            return 0;
        }
    }
    return -1;
}

int main(int argc, char **argv)
{
    fldi_feld_config_t cfg;
    fldi_feld_t *m;
    float *samples = NULL;
    wav_info_t info;
    unsigned char *pix;
    int i, nchars, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_feld_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            if (parse_mode(argv[++i], &cfg) != 0) {
                usage();
                return 1;
            }
        } else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--sql") && i + 1 < argc) {
            cfg.squelch_on = 1;
            cfg.squelch_level = atof(argv[++i]);
        } else {
            usage();
            return 1;
        }
    }
    if (argc < 2) {
        usage();
        return 1;
    }
    if (wav_read_mono(argv[1], &samples, &info) != 0) {
        fprintf(stderr, "felddecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_feld_native_rate(cfg.variant);
    if (info.rate != native) {
        fprintf(stderr, "felddecode: %s: rate %d, need %d\n",
            argv[1], info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_feld_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "felddecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_feld_rx_max_chars(m, info.samples) + 1;
    pix = (unsigned char *)malloc((size_t)cap);
    if (pix == NULL) {
        fprintf(stderr, "felddecode: out of memory\n");
        fldi_feld_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_feld_rx_feed(m, samples, info.samples, pix,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "felddecode: decode failed\n");
        free(pix);
        fldi_feld_free(m);
        free(samples);
        return 1;
    }
    fwrite(pix, 1, (size_t)nchars, stdout);
    free(pix);
    fldi_feld_free(m);
    free(samples);
    return 0;
}
