/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/dtmf.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: dtmfdecode <file.wav> [options]\n"
        "  --sql N       detection floor N (default 5)\n");
}

int main(int argc, char **argv)
{
    fldi_dtmf_config_t cfg;
    fldi_dtmf_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, cap;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_dtmf_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--sql") && i + 1 < argc)
            cfg.squelch_level = atof(argv[++i]);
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
        fprintf(stderr, "dtmfdecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    cfg.sample_rate = info.rate;
    m = fldi_dtmf_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "dtmfdecode: rate %d unsupported\n",
            info.rate);
        free(samples);
        return 1;
    }
    cap = fldi_dtmf_rx_max_chars(m, info.samples) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "dtmfdecode: out of memory\n");
        fldi_dtmf_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_dtmf_rx_feed(m, samples, info.samples, text,
        cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "dtmfdecode: decode failed\n");
        free(text);
        fldi_dtmf_free(m);
        free(samples);
        return 1;
    }
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_dtmf_free(m);
    free(samples);
    return 0;
}
