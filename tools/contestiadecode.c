/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "wav.h"
#include <fldigi/contestia.h>

static void usage(void)
{
    fprintf(stderr,
        "usage: contestiadecode <file.wav> [options]\n"
        "  --tones N     4, 8, 16, 32, 64 (default 8)\n"
        "  --bw N        125, 250, 500, 1000, 2000 (default 500)\n"
        "  --center N    center frequency in Hz (default 1500)\n"
        "  --reverse     reverse tones\n"
        "  --smargin N   sync search margin (default 8)\n"
        "  --sinteg N    sync integration length (default 4)\n"
        "  --no-8bit     disable the 8-bit escape layer\n");
}

int main(int argc, char **argv)
{
    fldi_contestia_config_t cfg;
    fldi_contestia_t *m;
    float *samples = NULL;
    wav_info_t info;
    char *text;
    int i, nchars, got, cap, native;

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    fldi_contestia_default_config(&cfg);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--tones") && i + 1 < argc)
            cfg.tones = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--bw") && i + 1 < argc)
            cfg.bandwidth = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--center") && i + 1 < argc)
            cfg.center_hz = atof(argv[++i]);
        else if (!strcmp(argv[i], "--reverse"))
            cfg.reverse = 1;
        else if (!strcmp(argv[i], "--smargin") && i + 1 < argc)
            cfg.smargin = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sinteg") && i + 1 < argc)
            cfg.sinteg = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--no-8bit"))
            cfg.bit8 = 0;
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
        fprintf(stderr, "contestiadecode: %s: %s\n", argv[1],
            wav_last_error());
        return 1;
    }
    native = fldi_contestia_native_rate();
    if (info.rate != native) {
        fprintf(stderr, "contestiadecode: %s: rate %d, need %d\n",
            argv[1], info.rate, native);
        free(samples);
        return 1;
    }
    m = fldi_contestia_alloc(&cfg);
    if (m == NULL) {
        fprintf(stderr, "contestiadecode: invalid configuration\n");
        free(samples);
        return 1;
    }
    cap = fldi_contestia_rx_max_chars(m, info.samples) +
        fldi_contestia_rx_flush_max_chars(m) + 1;
    text = (char *)malloc((size_t)cap);
    if (text == NULL) {
        fprintf(stderr, "contestiadecode: out of memory\n");
        fldi_contestia_free(m);
        free(samples);
        return 1;
    }
    nchars = fldi_contestia_rx_feed(m, samples, info.samples,
        text, cap - 1);
    if (nchars < 0) {
        fprintf(stderr, "contestiadecode: decode failed\n");
        free(text);
        fldi_contestia_free(m);
        free(samples);
        return 1;
    }
    got = fldi_contestia_rx_flush(m, text + nchars,
        cap - 1 - nchars);
    if (got < 0) {
        fprintf(stderr, "contestiadecode: flush failed\n");
        free(text);
        fldi_contestia_free(m);
        free(samples);
        return 1;
    }
    nchars += got;
    fwrite(text, 1, (size_t)nchars, stdout);
    free(text);
    fldi_contestia_free(m);
    free(samples);
    return 0;
}
