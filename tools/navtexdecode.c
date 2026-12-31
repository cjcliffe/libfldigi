/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/navtex.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: navtexdecode <file.wav> [options]\n"
        "  --sitorb      SITOR-B mode (default NAVTEX)\n"
        "  --reverse     invert receive polarity\n"
        "  --center N    center frequency in Hz (default 1000)\n");
}

int main(int argc, char **argv)
{
    fldi_navtex_config_t cfg;
    fldi_navtex_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_navtex_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--sitorb"))
            cfg.variant = FLDI_NAVTEX_SITORB;
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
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
        fprintf(stderr, "navtexdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    if (info.rate != fldi_navtex_native_rate(cfg.variant)) {
        fprintf(stderr, "navtexdecode: rate %d unsupported\n",
            info.rate);
        free(samples);
        return 1;
    }
    m = fldi_navtex_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "navtexdecode: bad configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_navtex_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "navtexdecode: out of memory\n");
        fldi_navtex_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_navtex_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "navtexdecode: decode failed\n");
        free(text);
        fldi_navtex_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_navtex_free(m);
    free(samples);
    return 0;
}
