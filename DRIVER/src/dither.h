/*
 * dither.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Floyd-Steinberg dither (8-bit grey, 255 = white) -> 1 bpp, 1 = black (as in PBM).
 */
#ifndef KXFLM_DITHER_H
#define KXFLM_DITHER_H

#include <stddef.h>

typedef struct {
    int width;
    int *err_cur;   /* errors of the current row, width + 2 */
    int *err_next;
} kx_dither_t;

int kx_dither_init(kx_dither_t *d, int width);
void kx_dither_free(kx_dither_t *d);

/* gray: width bytes; out: (width + 7) / 8 bytes, padding bits = 0. */
void kx_dither_row(kx_dither_t *d, const unsigned char *gray, unsigned char *out);

#endif
