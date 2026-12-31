/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/thor.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: thordecode <file.wav> [options]\n"
        "  --mode N      speed: micro, 4, 5, 8, 11, 16, 22, 25x4,\n"
        "                50x1, 50x2, 100 (default 16)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --bw N        filter bandwidth factor (default 2)\n"
        "  --fastcpu     full decode paths\n"
        "  --reverse     reverse tones\n"
        "  --no-filter   skip the bandpass filter\n"
        "  --hard-symbols  hard-symbol decoding\n"
        "  --hard-bits     hard-bit decoding\n"
        "  --no-preamble   skip preamble detection\n"
        "  --sec         print the secondary stream\n");
}

static int parse_mode(const char *s, fldi_thor_mode_t *mode)
{
    if (!strcmp(s, "micro"))
        *mode = FLDI_THOR_MICRO;
    else if (!strcmp(s, "4"))
        *mode = FLDI_THOR_4;
    else if (!strcmp(s, "5"))
        *mode = FLDI_THOR_5;
    else if (!strcmp(s, "8"))
        *mode = FLDI_THOR_8;
    else if (!strcmp(s, "11"))
        *mode = FLDI_THOR_11;
    else if (!strcmp(s, "16"))
        *mode = FLDI_THOR_16;
    else if (!strcmp(s, "22"))
        *mode = FLDI_THOR_22;
    else if (!strcmp(s, "25x4"))
        *mode = FLDI_THOR_25X4;
    else if (!strcmp(s, "50x1"))
        *mode = FLDI_THOR_50X1;
    else if (!strcmp(s, "50x2"))
        *mode = FLDI_THOR_50X2;
    else if (!strcmp(s, "100"))
        *mode = FLDI_THOR_100;
    else
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    fldi_thor_config_t cfg;
    fldi_thor_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text, *sec;
    int i, nchars, sec_n, cap, native, show_sec = 0;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_thor_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            if (parse_mode(argv[++i], &cfg.mode) != 0) {
                usage();
                return 1;
            }
        } else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--bw") && i + 1 < argc)
            cfg.filter_bw = atof(argv[++i]);
        else if (!strcmp(argv[i], "--fastcpu"))
            cfg.slowcpu = 0;
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--no-filter"))
            cfg.filter = 0;
        else if (!strcmp(argv[i], "--hard-symbols"))
            cfg.soft_symbols = 0;
        else if (!strcmp(argv[i], "--hard-bits"))
            cfg.soft_bits = 0;
        else if (!strcmp(argv[i], "--no-preamble"))
            cfg.preamble = 0;
        else if (!strcmp(argv[i], "--sec"))
            show_sec = 1;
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
        fprintf(stderr, "thordecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_thor_native_rate(cfg.mode);
    if (info.rate != native) {
        fprintf(stderr, "thordecode: %s: rate %d, need %d\n", argv[1],
            info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_thor_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "thordecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_thor_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    sec = (char *)malloc((size_t)cap);
    if (text == NULL || sec == NULL) {
        fprintf(stderr, "thordecode: out of memory\n");
        free(text);
        free(sec);
        fldi_thor_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_thor_rx_feed(m, samples, info.samples, text,
        cap - 1, sec, cap - 1, &sec_n);
    if (nchars < 0) {
        fprintf(stderr, "thordecode: decode failed\n");
        free(text);
        free(sec);
        fldi_thor_free(m);
        free(samples);
        return 1;
    }
    if (show_sec)
        fwrite(sec, 1, (size_t)sec_n, stdout);
    else
        fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    free(sec);
    fldi_thor_free(m);
    free(samples);
    return 0;
}
