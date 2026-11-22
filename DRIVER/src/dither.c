/*
 * dither.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "dither.h"

#include <stdlib.h>
#include <string.h>

int kx_dither_init(kx_dither_t *d, int width)
{
    d->width = width;
    d->err_cur = calloc((size_t)width + 2, sizeof(int));
    d->err_next = calloc((size_t)width + 2, sizeof(int));
    if (!d->err_cur || !d->err_next) {
        kx_dither_free(d);
        return -1;
    }
    return 0;
}

void kx_dither_free(kx_dither_t *d)
{
    free(d->err_cur);
    free(d->err_next);
    d->err_cur = d->err_next = NULL;
}

void kx_dither_row(kx_dither_t *d, const unsigned char *gray, unsigned char *out)
{
    int w = d->width;
    int *cur = d->err_cur + 1;   /* indices -1 .. w */
    int *next = d->err_next + 1;

    memset(out, 0, ((size_t)w + 7) / 8);

    for (int x = 0; x < w; x++) {
        int v = gray[x] + (cur[x] >= 0 ? (cur[x] + 8) / 16 : -((-cur[x] + 8) / 16));
        int black = v < 128;
        int e = v - (black ? 0 : 255);

        if (black)
            out[x >> 3] |= (unsigned char)(0x80 >> (x & 7));
        cur[x + 1] += e * 7;
        next[x - 1] += e * 3;
        next[x] += e * 5;
        next[x + 1] += e * 1;
    }

    int *t = d->err_cur;
    d->err_cur = d->err_next;
    d->err_next = t;
    memset(d->err_next, 0, ((size_t)w + 2) * sizeof(int));
}
