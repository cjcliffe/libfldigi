/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/mt63.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: mt63decode <file.wav> [options]\n"
        "  --variant N   0=500S 1=500L 2=1000S 3=1000L 4=2000S 5=2000L\n"
        "                (default 2)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --long        long receive integration\n");
}

int main(int argc, char **argv)
{
    fldi_mt63_config_t cfg;
    fldi_mt63_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap, tail;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_mt63_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--variant") && i + 1 < argc)
            cfg.variant = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--long"))
            cfg.long_integral = 1;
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
        fprintf(stderr, "mt63decode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    if (info.rate != fldi_mt63_native_rate(cfg.variant)) {
        fprintf(stderr, "mt63decode: rate %d unsupported\n",
            info.rate);
        free(samples);
        return 1;
    }
    m = fldi_mt63_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "mt63decode: bad configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_mt63_rx_max_chars(m, info.samples) + 1024;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "mt63decode: out of memory\n");
        fldi_mt63_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_mt63_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "mt63decode: decode failed\n");
        free(text);
        fldi_mt63_free(m);
        free(samples);
        return 1;
    }
    tail = fldi_mt63_rx_flush(m, text + nchars,
        cap - 1 - nchars);
    if (tail < 0) {
        fprintf(stderr, "mt63decode: flush failed\n");
        free(text);
        fldi_mt63_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)(nchars + tail), stdout);
    free(text);
    fldi_mt63_free(m);
    free(samples);
    return 0;
}
