/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/cw.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: cwdecode <file.wav> [options]\n"
        "  --wpm N       nominal speed (default 18)\n"
        "  --center N    sidetone frequency in Hz (default 1500)\n"
        "  --bw N        receive filter bandwidth in Hz (default 150)\n"
        "  --som         nearest-neighbor element decoding\n"
        "  --no-track    disable received-speed tracking\n");
}

int main(int argc, char **argv)
{
    fldi_cw_config_t cfg;
    fldi_cw_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_cw_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--wpm") && i + 1 < argc)
            cfg.wpm = atof(argv[++i]);
        else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--bw") && i + 1 < argc)
            cfg.bandwidth_hz = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--som"))
            cfg.use_som = 1;
        else if (!strcmp(argv[i], "--no-track"))
            cfg.track = 0;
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
        fprintf(stderr, "cwdecode: %s: %s\n", argv[1], wav_last_error());
        return 1;
    }
    cfg.samplerate = (float)info.rate;
    m = fldi_cw_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "cwdecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_cw_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "cwdecode: out of memory\n");
        fldi_cw_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_cw_rx_feed(m, samples, info.samples, text, cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "cwdecode: decode failed\n");
        free(text);
        fldi_cw_free(m);
        free(samples);
        return 1;
    }
    text[nchars] = '\0';
    printf("%s", text);
    free(text);
    fldi_cw_free(m);
    free(samples);
    return 0;
}
