/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wav.h"

#define WAV_FORMAT_PCM 1
#define WAV_FORMAT_FLOAT 3
#define WAV_FORMAT_EXTENSIBLE 0xFFFE

static char wav_err[128];

const char *wav_last_error(void)
{
    return wav_err;
}

static int wav_fail(const char *msg)
{
    snprintf(wav_err, sizeof(wav_err), "%s", msg);
    return -1;
}

typedef struct {
    const unsigned char *p;
    size_t n;
    size_t pos;
    int ok;
} wav_cur_t;

static unsigned wav_rd16(wav_cur_t *c)
{
    unsigned v = 0;

    if (c->pos + 2 <= c->n) {
        v = (unsigned)c->p[c->pos] | ((unsigned)c->p[c->pos + 1] << 8);
        c->pos += 2;
    } else {
        c->ok = 0;
    }
    return v;
}

static unsigned wav_rd32(wav_cur_t *c)
{
    unsigned v = 0;

    if (c->pos + 4 <= c->n) {
        v = (unsigned)c->p[c->pos] | ((unsigned)c->p[c->pos + 1] << 8) |
            ((unsigned)c->p[c->pos + 2] << 16) |
            ((unsigned)c->p[c->pos + 3] << 24);
        c->pos += 4;
    } else {
        c->ok = 0;
    }
    return v;
}

static int wav_rd_tag(wav_cur_t *c, char tag[4])
{
    if (c->pos + 4 > c->n) {
        c->ok = 0;
        return 0;
    }
    memcpy(tag, c->p + c->pos, 4);
    c->pos += 4;
    return 1;
}

static int wav_tag_is(const char tag[4], const char *s)
{
    return tag[0] == s[0] && tag[1] == s[1] && tag[2] == s[2] && tag[3] == s[3];
}

static void wav_put16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
}

static void wav_put32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu);
    p[3] = (unsigned char)((v >> 24) & 0xFFu);
}

typedef struct {
    unsigned audio_fmt;
    unsigned channels;
    unsigned rate;
    unsigned bits;
    size_t data_off;
    size_t data_len;
} wav_fmt_t;

static int wav_load_file(const char *path, unsigned char **raw,
    size_t *size, const char **err)
{
    FILE *f = NULL;
    long len = 0;
    unsigned char *buf = NULL;

    f = fopen(path, "rb");
    if (f == NULL) {
        *err = "cannot open file";
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        *err = "cannot size file";
        fclose(f);
        return -1;
    }
    buf = (unsigned char *)malloc(len > 0 ? (size_t)len : 1);
    if (buf == NULL) {
        *err = "out of memory";
        fclose(f);
        return -1;
    }
    if (len > 0 && fread(buf, 1, (size_t)len, f) != (size_t)len) {
        *err = "cannot read file";
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);
    *raw = buf;
    *size = (size_t)len;
    return 0;
}

static int wav_scan(const unsigned char *raw, size_t size,
    wav_fmt_t *fmt, const char **err)
{
    wav_cur_t c;
    char tag[4];
    int have_fmt = 0, have_data = 0;

    c.p = raw;
    c.n = size;
    c.pos = 0;
    c.ok = 1;
    fmt->audio_fmt = 0;
    fmt->channels = 0;
    fmt->rate = 0;
    fmt->bits = 0;
    fmt->data_off = 0;
    fmt->data_len = 0;
    if (!wav_rd_tag(&c, tag) || !wav_tag_is(tag, "RIFF")) {
        *err = "not a RIFF file";
        return -1;
    }
    wav_rd32(&c);
    if (!wav_rd_tag(&c, tag) || !wav_tag_is(tag, "WAVE")) {
        *err = "not a WAVE file";
        return -1;
    }
    while (c.ok && c.pos + 8 <= c.n) {
        unsigned chunk_len;
        size_t next;

        wav_rd_tag(&c, tag);
        chunk_len = wav_rd32(&c);
        next = c.pos + chunk_len;
        if (!c.ok || next > c.n || next < c.pos) {
            *err = "chunk overruns file";
            return -1;
        }
        if (wav_tag_is(tag, "fmt ")) {
            if (chunk_len < 16) {
                *err = "truncated fmt chunk";
                return -1;
            }
            fmt->audio_fmt = wav_rd16(&c);
            fmt->channels = wav_rd16(&c);
            fmt->rate = wav_rd32(&c);
            wav_rd32(&c);
            wav_rd16(&c);
            fmt->bits = wav_rd16(&c);
            if (fmt->audio_fmt == WAV_FORMAT_EXTENSIBLE) {
                /* Extension: byte count, valid bits, channel mask,
                 * then a GUID whose first field is the real tag. */
                if (chunk_len < 40) {
                    *err = "truncated extensible fmt chunk";
                    return -1;
                }
                c.pos += 2 + 2 + 4;
                fmt->audio_fmt = wav_rd16(&c);
            }
            have_fmt = 1;
        } else if (wav_tag_is(tag, "data") && !have_data) {
            fmt->data_off = c.pos;
            fmt->data_len = chunk_len;
            have_data = 1;
        }
        c.pos = next;
        /* Chunks are word-aligned; skip the pad byte after odd sizes. */
        if ((chunk_len & 1) != 0 && c.pos < c.n)
            c.pos++;
    }
    if (!c.ok) {
        *err = "truncated file";
        return -1;
    }
    if (!have_fmt) {
        *err = "missing fmt chunk";
        return -1;
    }
    if (!have_data) {
        *err = "missing data chunk";
        return -1;
    }
    return 0;
}

int wav_read_mono(const char *path, float **samples, wav_info_t *info)
{
    unsigned char *raw = NULL;
    size_t size = 0;
    wav_fmt_t fmt;
    unsigned audio_fmt = 0, channels = 0, rate = 0, bits = 0;
    size_t data_off = 0, data_len = 0;
    size_t block, frames, i, ch;
    const unsigned char *p;
    float *out = NULL;
    const char *err = NULL;

    if (path == NULL || samples == NULL || info == NULL) {
        err = "null argument";
        goto done;
    }
    *samples = NULL;
    if (wav_load_file(path, &raw, &size, &err) != 0)
        goto done;
    if (wav_scan(raw, size, &fmt, &err) != 0)
        goto done;
    audio_fmt = fmt.audio_fmt;
    channels = fmt.channels;
    rate = fmt.rate;
    bits = fmt.bits;
    data_off = fmt.data_off;
    data_len = fmt.data_len;
    if (audio_fmt != WAV_FORMAT_PCM && audio_fmt != WAV_FORMAT_FLOAT) {
        err = "unsupported format (want PCM or float)";
        goto done;
    }
    if (audio_fmt == WAV_FORMAT_FLOAT && bits != 32) {
        err = "float WAV must be 32-bit";
        goto done;
    }
    if (audio_fmt == WAV_FORMAT_PCM &&
        bits != 8 && bits != 16 && bits != 24 && bits != 32) {
        err = "unsupported PCM depth";
        goto done;
    }
    if (channels == 0 || rate == 0 || channels > (unsigned)INT_MAX ||
        rate > (unsigned)INT_MAX) {
        err = "bad fmt values";
        goto done;
    }
    block = (size_t)channels * (bits / 8);
    if (data_len % block != 0) {
        err = "data size misaligned";
        goto done;
    }
    frames = data_len / block;
    if (frames > (size_t)INT_MAX) {
        err = "file too large";
        goto done;
    }
    info->rate = (int)rate;
    info->channels = (int)channels;
    info->bits = (int)bits;
    info->samples = (int)frames;
    if (frames == 0)
        goto done;

    out = (float *)malloc(frames * sizeof(*out));
    if (out == NULL) {
        err = "out of memory";
        goto done;
    }
    p = raw + data_off;
    for (i = 0; i < frames; i++) {
        double acc = 0.0;

        for (ch = 0; ch < channels; ch++) {
            if (audio_fmt == WAV_FORMAT_FLOAT) {
                unsigned u = (unsigned)p[0] | ((unsigned)p[1] << 8) |
                    ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
                float v;

                /* Assumes IEEE-754 little-endian host float. */
                memcpy(&v, &u, 4);
                acc += v;
                p += 4;
            } else if (bits == 8) {
                acc += ((double)p[0] - 128.0) / 128.0;
                p += 1;
            } else if (bits == 16) {
                int s = (int)p[0] | ((int)p[1] << 8);

                if (s >= 32768)
                    s -= 65536;
                acc += (double)s / 32768.0;
                p += 2;
            } else if (bits == 24) {
                int s = (int)p[0] | ((int)p[1] << 8) | ((int)p[2] << 16);

                if (s >= 8388608)
                    s -= 16777216;
                acc += (double)s / 8388608.0;
                p += 3;
            } else {
                unsigned u = (unsigned)p[0] | ((unsigned)p[1] << 8) |
                    ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
                double s = u >= 0x80000000u ?
                    (double)u - 4294967296.0 : (double)u;

                acc += s / 2147483648.0;
                p += 4;
            }
        }
        out[i] = (float)(acc / (double)channels);
    }
    *samples = out;
    out = NULL;

done:
    free(out);
    free(raw);
    if (err != NULL)
        return wav_fail(err);
    return 0;
}

int wav_read_s16(const char *path, int16_t **samples,
    wav_info_t *info)
{
    unsigned char *raw = NULL;
    size_t size = 0;
    wav_fmt_t fmt;
    size_t frames, i;
    const unsigned char *p;
    int16_t *out = NULL;
    const char *err = NULL;

    if (path == NULL || samples == NULL || info == NULL) {
        err = "null argument";
        goto done;
    }
    *samples = NULL;
    if (wav_load_file(path, &raw, &size, &err) != 0)
        goto done;
    if (wav_scan(raw, size, &fmt, &err) != 0)
        goto done;
    if (fmt.audio_fmt != WAV_FORMAT_PCM || fmt.bits != 16 ||
        fmt.channels != 1) {
        err = "want mono 16-bit PCM";
        goto done;
    }
    if (fmt.rate == 0 || fmt.rate > (unsigned)INT_MAX) {
        err = "bad fmt values";
        goto done;
    }
    if (fmt.data_len % 2 != 0) {
        err = "data size misaligned";
        goto done;
    }
    frames = fmt.data_len / 2;
    if (frames > (size_t)INT_MAX) {
        err = "file too large";
        goto done;
    }
    info->rate = (int)fmt.rate;
    info->channels = 1;
    info->bits = 16;
    info->samples = (int)frames;
    if (frames == 0)
        goto done;
    out = (int16_t *)malloc(frames * sizeof(*out));
    if (out == NULL) {
        err = "out of memory";
        goto done;
    }
    p = raw + fmt.data_off;
    for (i = 0; i < frames; i++) {
        int s = (int)p[0] | ((int)p[1] << 8);

        if (s >= 32768)
            s -= 65536;
        out[i] = (int16_t)s;
        p += 2;
    }
    *samples = out;
    out = NULL;

done:
    free(out);
    free(raw);
    if (err != NULL)
        return wav_fail(err);
    return 0;
}

int wav_load_s16(const char *dir, const char *name, int rate,
    int16_t **samples, int *count)
{
    size_t len;
    char *path = NULL;
    wav_info_t info;
    int rc;

    if (dir == NULL || name == NULL || samples == NULL ||
        count == NULL || rate <= 0)
        return wav_fail("null argument");
    *samples = NULL;
    *count = 0;
    len = strlen(dir) + 1 + strlen(name) + 1;
    path = (char *)malloc(len);
    if (path == NULL)
        return wav_fail("out of memory");
    snprintf(path, len, "%s/%s", dir, name);
    rc = wav_read_s16(path, samples, &info);
    free(path);
    if (rc != 0)
        return rc;
    if (info.rate != rate) {
        free(*samples);
        *samples = NULL;
        return wav_fail("wrong sample rate");
    }
    *count = info.samples;
    return 0;
}

int wav_write_mono16(const char *path, const float *samples, int count,
    int rate)
{
    FILE *f = NULL;
    unsigned char head[44];
    unsigned char *data = NULL;
    unsigned data_len;
    int i;
    const char *err = NULL;

    if (path == NULL || (samples == NULL && count > 0) || count < 0 ||
        rate <= 0) {
        err = "bad argument";
        goto done;
    }
    data_len = (unsigned)count * 2u;
    memcpy(head, "RIFF", 4);
    wav_put32(head + 4, 36u + data_len);
    memcpy(head + 8, "WAVEfmt ", 8);
    wav_put32(head + 16, 16);
    wav_put16(head + 20, WAV_FORMAT_PCM);
    wav_put16(head + 22, 1);
    wav_put32(head + 24, (unsigned)rate);
    wav_put32(head + 28, (unsigned)rate * 2u);
    wav_put16(head + 32, 2);
    wav_put16(head + 34, 16);
    memcpy(head + 36, "data", 4);
    wav_put32(head + 40, data_len);

    data = (unsigned char *)malloc(data_len > 0 ? data_len : 1);
    if (data == NULL) {
        err = "out of memory";
        goto done;
    }
    for (i = 0; i < count; i++) {
        float x = samples[i];
        int s;
        unsigned u;

        if (x > 1.0f)
            x = 1.0f;
        else if (x < -1.0f)
            x = -1.0f;
        /* Round half away from zero without dragging in libm. Full
         * scale clips to the asymmetric rails (+32767/-32768). */
        s = (int)(x * 32768.0f + (x >= 0.0f ? 0.5f : -0.5f));
        if (s > 32767)
            s = 32767;
        else if (s < -32768)
            s = -32768;
        u = s < 0 ? (unsigned)(s + 65536) : (unsigned)s;
        wav_put16(data + (size_t)i * 2, u);
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        err = "cannot open file";
        goto done;
    }
    if (fwrite(head, 1, sizeof(head), f) != sizeof(head) ||
        (data_len > 0 && fwrite(data, 1, data_len, f) != data_len)) {
        err = "cannot write file";
        goto done;
    }
    if (fclose(f) != 0) {
        f = NULL;
        err = "cannot finish file";
        goto done;
    }
    f = NULL;

done:
    free(data);
    if (f != NULL)
        fclose(f);
    if (err != NULL)
        return wav_fail(err);
    return 0;
}
