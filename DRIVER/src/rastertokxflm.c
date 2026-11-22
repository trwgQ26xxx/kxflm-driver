/*
 * rastertokxflm.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * rastertokxflm - CUPS filter for the Panasonic KX-FLM651/653 (GDI/JBIG).
 *
 * Input: CUPS raster (application/vnd.cups-raster), 8-bit grey (W/SW/K) or 1-bit.
 * Output: PRN stream identical to gen_prn.py's (ESC&&... + JBIG bands of 512 lines).
 *
 * Manual usage (without CUPS):  ./rastertokxflm job user title copies "options" file.ras > out.prn
 * Options (argv[5]):  TonerSave=True   MediaType=Plain|Transparency|Envelope|Thick
 * Paper size and resolution (300/600) come from the raster header.
 */
#include <cups/cups.h>
#include <cups/raster.h>
#include <ctype.h>
#include <fcntl.h>
#include <iconv.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "band.h"
#include "buf.h"
#include "dither.h"
#include "geometry.h"
#include "monitor.h"

#define BAND_LINES 512

static volatile sig_atomic_t stop_wait;

static void on_term(int sig)
{
    (void)sig;
    stop_wait = 1;
}

static void emit(kx_buf_t *b, const char *fmt, ...)
{
    char tmp[64];
    va_list ap;

    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    kx_buf_append(b, "\x1b", 1);
    kx_buf_append(b, tmp, (size_t)n);
}

static void put_le(kx_buf_t *b, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        unsigned char c = (unsigned char)(v >> (8 * i));
        kx_buf_append(b, &c, 1);
    }
}

/* ESC*b0W + <IHHHHHH> (length, last, first, type 0x0b, lines, 0, 0) + JBIG data */
static void emit_band(kx_buf_t *out, const kx_buf_t *jb, int end, int first, int lines)
{
    emit(out, "*b0W");
    put_le(out, (uint32_t)jb->len, 4);
    put_le(out, (uint32_t)end, 2);
    put_le(out, (uint32_t)first, 2);
    put_le(out, 0x0B, 2);
    put_le(out, (uint32_t)lines, 2);
    put_le(out, 0, 2);
    put_le(out, 0, 2);
    if (jb->len)
        kx_buf_append(out, jb->data, jb->len);
}

/* ESC&&0U: type, field length, CP1250 text zero-padded (last byte always 0) */
static void emit_0u(kx_buf_t *out, int type, size_t n, const char *utf8)
{
    unsigned char field[80] = {0};
    char *in = (char *)utf8, *o = (char *)field;
    size_t inleft = strlen(utf8), outleft = n - 1;
    iconv_t cd = iconv_open("CP1250//TRANSLIT", "UTF-8");

    if (cd != (iconv_t)-1) {
        iconv(cd, &in, &inleft, &o, &outleft);
        iconv_close(cd);
    } else {
        for (size_t i = 0; i < n - 1 && utf8[i]; i++)
            field[i] = (unsigned char)((utf8[i] & 0x80) ? '?' : utf8[i]);
    }
    emit(out, "&&0U");
    kx_buf_append(out, (unsigned char[]){(unsigned char)type, (unsigned char)n}, 2);
    kx_buf_append(out, field, n);
}

/* Upper-case host name without the domain part. */
static void short_host(char *host, size_t n)
{
    snprintf(host, n, "LINUX");
    gethostname(host, n - 1);
    host[n - 1] = 0;
    for (char *c = host; *c; c++) {
        if (*c == '.') {
            *c = 0;
            break;
        }
        *c = (char)toupper((unsigned char)*c);
    }
}

static int media_code(const char *media)
{
    if (!media || !*media)
        return 0;
    if (!strcasecmp(media, "Transparency") || !strcasecmp(media, "Folia"))
        return 1;
    if (!strcasecmp(media, "Envelope") || !strcasecmp(media, "Koperta"))
        return 2;
    if (!strcasecmp(media, "Thick") || !strcasecmp(media, "Labels") ||
        !strcasecmp(media, "Gruby") || !strcasecmp(media, "Etykiety"))
        return 3;
    return 0;
}

static int is_true(const char *v)
{
    return v && (!strcasecmp(v, "true") || !strcasecmp(v, "on") || !strcasecmp(v, "yes") || !strcmp(v, "1"));
}

/* Unpack a raster line to 8-bit grey (255 = white). */
static int to_gray(const unsigned char *line, const cups_page_header2_t *h, unsigned char *gray)
{
    int k = h->cupsColorSpace == CUPS_CSPACE_K;
    unsigned w = h->cupsWidth;

    if (h->cupsColorSpace != CUPS_CSPACE_W && h->cupsColorSpace != CUPS_CSPACE_SW && !k)
        return -1;
    if (h->cupsBitsPerPixel == 8) {
        for (unsigned x = 0; x < w; x++)
            gray[x] = k ? (unsigned char)(255 - line[x]) : line[x];
    } else if (h->cupsBitsPerPixel == 1) {
        for (unsigned x = 0; x < w; x++) {
            int bit = (line[x >> 3] >> (7 - (x & 7))) & 1;
            gray[x] = (unsigned char)((bit ^ k) ? 255 : 0);
        }
    } else {
        return -1;
    }
    return 0;
}

static int process_page(cups_raster_t *ras, const cups_page_header2_t *h, const kx_geometry_t *g,
                        int media, kx_buf_t *out)
{
    int src_w = (int)h->cupsWidth, src_h = (int)h->cupsHeight;
    int ox = (src_w - g->width) / 2, oy = (src_h - g->height) / 2; /* centre crop to the printable area */
    int stride = (g->width + 7) / 8;
    int ret = -1, cur = 0, first = 1, rows_in_band = 0;
    unsigned char *line = malloc(h->cupsBytesPerLine), *gray = malloc(h->cupsWidth);
    unsigned char *row = malloc((size_t)g->width);
    unsigned char *band = malloc((size_t)stride * BAND_LINES);
    kx_dither_t d;
    kx_buf_t jb = {0};

    if (!line || !gray || !row || !band || kx_dither_init(&d, g->width))
        goto done;

    emit(out, "&&%dY", media);
    emit(out, "&l%dA", g->paper->code);
    emit(out, "&l4H");
    emit(out, "&&11W");
    emit(out, "*r%dS", g->width);
    emit(out, "*r%dT", g->height);
    emit(out, "&a%dL", g->L);
    emit(out, "&l%dE", g->E);

    for (int r = 0; r < g->height; r++) {
        int sy = r + oy;

        memset(row, 255, (size_t)g->width);
        if (sy >= 0 && sy < src_h) {
            while (cur <= sy) {
                if (cupsRasterReadPixels(ras, line, h->cupsBytesPerLine) != h->cupsBytesPerLine) {
                    fprintf(stderr, "ERROR: Raster too short (line %d)\n", cur);
                    goto done;
                }
                cur++;
            }
            if (to_gray(line, h, gray)) {
                fprintf(stderr, "ERROR: Unsupported raster color space/depth\n");
                goto done;
            }
            for (int x = 0; x < g->width; x++) {
                int sx = x + ox;
                if (sx >= 0 && sx < src_w)
                    row[x] = gray[sx];
            }
        }
        kx_dither_row(&d, row, band + (size_t)rows_in_band * stride);
        rows_in_band++;

        if (rows_in_band == BAND_LINES || r == g->height - 1) {
            jb.len = 0;
            kx_jbig_band(band, g->width, rows_in_band, &jb);
            emit_band(out, &jb, 0, first, rows_in_band);
            first = 0;
            rows_in_band = 0;
        }
    }
    while (cur < src_h) { /* raster excess outside the printable area */
        if (cupsRasterReadPixels(ras, line, h->cupsBytesPerLine) != h->cupsBytesPerLine)
            break;
        cur++;
    }
    jb.len = 0;
    emit_band(out, &jb, 1, 0, 0);
    ret = 0;
done:
    kx_dither_free(&d);
    kx_buf_free(&jb);
    free(line);
    free(gray);
    free(row);
    free(band);
    return ret;
}

int main(int argc, char *argv[])
{
    if (argc < 6 || argc > 7) {
        fprintf(stderr, "Usage: %s job user title copies options [file]\n", argv[0]);
        return 1;
    }
    int fd = 0;
    if (argc == 7 && (fd = open(argv[6], O_RDONLY)) < 0) {
        perror("ERROR: open");
        return 1;
    }
    cups_option_t *opts = NULL;
    int nopts = cupsParseOptions(argv[5], 0, &opts);
    int toner_save = is_true(cupsGetOption("TonerSave", nopts, opts));
    const char *opt_media = cupsGetOption("MediaType", nopts, opts);

    cups_raster_t *ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
    cups_page_header2_t h;
    kx_buf_t out = {0};
    int pages = 0, status = 0, copies = 1;
    kx_monitor_t *mon = kx_monitor_start(getenv("DEVICE_URI"));

    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    while (cupsRasterReadHeader2(ras, &h)) {
        int dpi = (int)h.HWResolution[0];
        const kx_paper_t *p = kx_find_paper((int)h.PageSize[0], (int)h.PageSize[1]);
        kx_geometry_t g;

        if (!p) {
            fprintf(stderr, "ERROR: Unsupported paper size %dx%d pt\n", (int)h.PageSize[0], (int)h.PageSize[1]);
            status = 1;
            break;
        }
        if (kx_geometry(p, dpi, &g)) {
            fprintf(stderr, "ERROR: Unsupported resolution %d dpi (300/600)\n", dpi);
            status = 1;
            break;
        }
        if (pages == 0) {
            char host[64];

            copies = h.NumCopies > 0 ? (int)h.NumCopies : atoi(argv[4]);
            if (copies < 1 || copies > 999)
                copies = 1;
            short_host(host, sizeof host);
            emit(&out, "&&0Z");
            emit_0u(&out, 0, 20, argv[2]);
            emit_0u(&out, 2, 80, argv[3]);
            emit_0u(&out, 3, 16, "127.0.0.1");
            emit_0u(&out, 1, 16, host);
            emit(&out, "&l%dX", copies);
            emit(&out, toner_save ? "&&1X" : "&&0X");
            emit(&out, "&r%cW", dpi == 600 ? '0' : '1');
            emit(&out, "&r%cL", dpi == 600 ? '0' : '1');
        }
        int media = media_code(h.MediaType[0] ? h.MediaType : opt_media);
        if (process_page(ras, &h, &g, media, &out)) {
            status = 1;
            break;
        }
        pages++;
        fprintf(stderr, "PAGE: %d 1\n", pages);
        fwrite(out.data, 1, out.len, stdout);
        out.len = 0;
    }
    if (!status && pages) {
        emit(&out, "&&1Z");
        fwrite(out.data, 1, out.len, stdout);
    }
    fflush(stdout);
    if (mon) {
        /* EOF for the backend, then wait for the print to finish (SIGTERM = job cancelled) */
        fclose(stdout);
        if (!status && pages) {
            struct sigaction sa = {.sa_handler = on_term};

            sigaction(SIGTERM, &sa, NULL);
            kx_monitor_wait(mon, (unsigned long)pages * (unsigned long)copies, &stop_wait);
        }
        kx_monitor_finish(mon);
    }
    if (!status && !pages)
        fprintf(stderr, "INFO: Empty raster\n");
    kx_buf_free(&out);
    cupsRasterClose(ras);
    cupsFreeOptions(nopts, opts);
    return status;
}
