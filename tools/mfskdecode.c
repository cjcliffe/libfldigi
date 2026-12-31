/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/mfsk.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: mfskdecode <file.wav> [options]\n"
        "  --mode N      4, 8, 11, 16, 22, 31, 32, 64, 128,\n"
        "                64l, 128l (default 16)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --reverse     reverse tones\n"
        "  --no-afc      disable automatic frequency control\n");
}

static int parse_mode(const char *s, fldi_mfsk_mode_t *mode)
{
    if (!strcmp(s, "4"))
        *mode = FLDI_MFSK4;
    else if (!strcmp(s, "8"))
        *mode = FLDI_MFSK8;
    else if (!strcmp(s, "11"))
        *mode = FLDI_MFSK11;
    else if (!strcmp(s, "16"))
        *mode = FLDI_MFSK16;
    else if (!strcmp(s, "22"))
        *mode = FLDI_MFSK22;
    else if (!strcmp(s, "31"))
        *mode = FLDI_MFSK31;
    else if (!strcmp(s, "32"))
        *mode = FLDI_MFSK32;
    else if (!strcmp(s, "64"))
        *mode = FLDI_MFSK64;
    else if (!strcmp(s, "128"))
        *mode = FLDI_MFSK128;
    else if (!strcmp(s, "64l"))
        *mode = FLDI_MFSK64L;
    else if (!strcmp(s, "128l"))
        *mode = FLDI_MFSK128L;
    else
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    fldi_mfsk_config_t cfg;
    fldi_mfsk_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_mfsk_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            if (parse_mode(argv[++i], &cfg.mode) != 0) {
                usage();
                return 1;
            }
        } else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = atof(argv[++i]);
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--no-afc"))
            cfg.afc = 0;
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
        fprintf(stderr, "mfskdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_mfsk_native_rate(cfg.mode);
    if (info.rate != native) {
        fprintf(stderr, "mfskdecode: %s: rate %d, need %d\n", argv[1],
            info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_mfsk_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "mfskdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_mfsk_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "mfskdecode: out of memory\n");
        fldi_mfsk_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_mfsk_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "mfskdecode: decode failed\n");
        free(text);
        fldi_mfsk_free(m);
        free(samples);
        return 1;
    }
    text[nchars] = '\0';
    printf("%s", text);
    free(text);
    fldi_mfsk_free(m);
    free(samples);
    return 0;
}
