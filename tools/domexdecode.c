/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/dominoex.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: domexdecode <file.wav> [options]\n"
        "  --mode N      speed: micro, 4, 5, 8, 11, 16, 22, 44, 88\n"
        "                (default 11)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --bw N        filter bandwidth factor (default 2)\n"
        "  --fec         MultiPSK-compatible FEC\n"
        "  --slowcpu     reduced decode paths\n"
        "  --reverse     reverse tones\n"
        "  --no-filter   skip the bandpass filter\n"
        "  --sec         print the secondary stream\n");
}

static int parse_mode(const char *s, fldi_dominoex_mode_t *mode)
{
    if (!strcmp(s, "micro"))
        *mode = FLDI_DOMINOEX_MICRO;
    else if (!strcmp(s, "4"))
        *mode = FLDI_DOMINOEX_4;
    else if (!strcmp(s, "5"))
        *mode = FLDI_DOMINOEX_5;
    else if (!strcmp(s, "8"))
        *mode = FLDI_DOMINOEX_8;
    else if (!strcmp(s, "11"))
        *mode = FLDI_DOMINOEX_11;
    else if (!strcmp(s, "16"))
        *mode = FLDI_DOMINOEX_16;
    else if (!strcmp(s, "22"))
        *mode = FLDI_DOMINOEX_22;
    else if (!strcmp(s, "44"))
        *mode = FLDI_DOMINOEX_44;
    else if (!strcmp(s, "88"))
        *mode = FLDI_DOMINOEX_88;
    else
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    fldi_dominoex_config_t cfg;
    fldi_dominoex_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text, *sec;
    int i, nchars, sec_n, cap, native, show_sec = 0;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_dominoex_default_config(&cfg);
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
        else if (!strcmp(argv[i], "--fec"))
            cfg.fec = 1;
        else if (!strcmp(argv[i], "--slowcpu"))
            cfg.slowcpu = 1;
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--no-filter"))
            cfg.filter = 0;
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
        fprintf(stderr, "domexdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_dominoex_native_rate(cfg.mode);
    if (info.rate != native) {
        fprintf(stderr, "domexdecode: %s: rate %d, need %d\n", argv[1],
            info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_dominoex_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "domexdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_dominoex_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    sec = (char *)malloc((size_t)cap);
    if (text == NULL || sec == NULL) {
        fprintf(stderr, "domexdecode: out of memory\n");
        free(text);
        free(sec);
        fldi_dominoex_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_dominoex_rx_feed(m, samples, info.samples, text,
        cap - 1, sec, cap - 1, &sec_n);
    if (nchars < 0) {
        fprintf(stderr, "domexdecode: decode failed\n");
        free(text);
        free(sec);
        fldi_dominoex_free(m);
        free(samples);
        return 1;
    }
    if (show_sec)
        fwrite(sec, 1, (size_t)sec_n, stdout);
    else {
        text[nchars] = '\0';
        printf("%s", text);
    }
    free(text);
    free(sec);
    fldi_dominoex_free(m);
    free(samples);
    return 0;
}
