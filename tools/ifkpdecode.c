/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/ifkp.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: ifkpdecode <file.wav> [options]\n"
        "  --mode NAME   baud05, baud10, baud20 (default baud10)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --sql N       squelch on with metric level N\n");
}

typedef struct {
    const char *name;
    fldi_ifkp_variant_t variant;
} ifkp_mode_name;

static const ifkp_mode_name ifkp_mode_names[] = {
    { "baud05", FLDI_IFKP_BAUD05 },
    { "baud10", FLDI_IFKP_BAUD10 },
    { "baud20", FLDI_IFKP_BAUD20 }
};

static int parse_mode(const char *s, fldi_ifkp_variant_t *mode)
{
    size_t i;

    for (i = 0;
        i < sizeof(ifkp_mode_names) /
            sizeof(ifkp_mode_names[0]);
        i++) {
        if (!strcmp(s, ifkp_mode_names[i].name)) {
            *mode = ifkp_mode_names[i].variant;
            return 0;
        }
    }
    return -1;
}

int main(int argc, char **argv)
{
    fldi_ifkp_config_t cfg;
    fldi_ifkp_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_ifkp_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            if (parse_mode(argv[++i], &cfg.variant) != 0) {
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
        fprintf(stderr, "ifkpdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_ifkp_native_rate(cfg.variant);
    if (info.rate != native) {
        fprintf(stderr, "ifkpdecode: %s: rate %d, need %d\n",
            argv[1], info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_ifkp_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "ifkpdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_ifkp_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "ifkpdecode: out of memory\n");
        fldi_ifkp_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_ifkp_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "ifkpdecode: decode failed\n");
        free(text);
        fldi_ifkp_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_ifkp_free(m);
    free(samples);
    return 0;
}
