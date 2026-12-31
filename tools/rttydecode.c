/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/rtty.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: rttydecode <file.wav> [options]\n"
        "  --baud N      symbol rate (default 45)\n"
        "  --shift N     mark/space separation in Hz (default 170)\n"
        "  --bits N      data bits: 5, 7, 8 (default 5)\n"
        "  --parity S    none, even, odd, zero, one (default none)\n"
        "  --stop N      stop bits: 1, 1.5, 2 (default 1.5)\n"
        "  --center N    mark/space midpoint in Hz (default 1500)\n"
        "  --reverse     swap mark and space\n"
        "  --no-afc      disable AFC tracking\n");
}

static int parse_parity(const char *s, fldi_rtty_parity_t *parity)
{
    if (!strcmp(s, "none"))
        *parity = FLDI_RTTY_PARITY_NONE;
    else if (!strcmp(s, "even"))
        *parity = FLDI_RTTY_PARITY_EVEN;
    else if (!strcmp(s, "odd"))
        *parity = FLDI_RTTY_PARITY_ODD;
    else if (!strcmp(s, "zero"))
        *parity = FLDI_RTTY_PARITY_ZERO;
    else if (!strcmp(s, "one"))
        *parity = FLDI_RTTY_PARITY_ONE;
    else
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    fldi_rtty_config_t cfg;
    fldi_rtty_t *m;
    float *samples = NULL, *audio;
    wav_info_t info;
    char *text;
    int i, n, nchars, cap;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_rtty_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--baud") && i + 1 < argc)
            cfg.baud = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--shift") && i + 1 < argc)
            cfg.shift_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--bits") && i + 1 < argc)
            cfg.bits = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--parity") && i + 1 < argc) {
            if (parse_parity(argv[++i], &cfg.parity) != 0) {
                usage();
                return 1;
            }
        } else if (!strcmp(argv[i], "--stop") && i + 1 < argc)
            cfg.stop_bits = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--no-afc"))
            cfg.afc_enabled = 0;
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
        fprintf(stderr, "rttydecode: %s: %s\n", argv[1], wav_last_error());
        return 1;
    }
    cfg.samplerate = (float)info.rate;
    m = fldi_rtty_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "rttydecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    audio = samples;
    n = info.samples;
    cap = fldi_rtty_rx_max_chars(m, n) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "rttydecode: out of memory\n");
        fldi_rtty_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_rtty_rx_feed(m, audio, n, text, cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "rttydecode: decode failed\n");
        free(text);
        fldi_rtty_free(m);
        free(samples);
        return 1;
    }
    text[nchars] = '\0';
    printf("%s", text);
    free(text);
    fldi_rtty_free(m);
    free(samples);
    return 0;
}
