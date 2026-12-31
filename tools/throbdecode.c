/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/throb.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: throbdecode <file.wav> [options]\n"
        "  --mode NAME   t1, t2, t4, x1, x2, x4 (default t4)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --reverse     reverse sideband\n"
        "  --sql N       squelch on with metric level N\n"
        "  --no-afc      disable frequency tracking\n");
}

typedef struct {
    const char *name;
    fldi_throb_variant_t variant;
} throb_mode_name;

static const throb_mode_name throb_mode_names[] = {
    { "t1", FLDI_THROB_T1 },
    { "t2", FLDI_THROB_T2 },
    { "t4", FLDI_THROB_T4 },
    { "x1", FLDI_THROB_TX1 },
    { "x2", FLDI_THROB_TX2 },
    { "x4", FLDI_THROB_TX4 }
};

static int parse_mode(const char *s, fldi_throb_variant_t *mode)
{
    size_t i;

    for (i = 0;
        i < sizeof(throb_mode_names) /
            sizeof(throb_mode_names[0]);
        i++) {
        if (!strcmp(s, throb_mode_names[i].name)) {
            *mode = throb_mode_names[i].variant;
            return 0;
        }
    }
    return -1;
}

int main(int argc, char **argv)
{
    fldi_throb_config_t cfg;
    fldi_throb_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_throb_default_config(&cfg);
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
        fprintf(stderr, "throbdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_throb_native_rate(cfg.variant);
    if (info.rate != native) {
        fprintf(stderr, "throbdecode: %s: rate %d, need %d\n",
            argv[1], info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_throb_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "throbdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_throb_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "throbdecode: out of memory\n");
        fldi_throb_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_throb_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "throbdecode: decode failed\n");
        free(text);
        fldi_throb_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_throb_free(m);
    free(samples);
    return 0;
}
