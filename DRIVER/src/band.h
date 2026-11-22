/*
 * band.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Encoding of a 1 bpp band to JBIG (libjbig), parameters as in `pbmtojbg -q -s <lines> -m 16 -o 0 -p 72`.
 */
#ifndef KXFLM_BAND_H
#define KXFLM_BAND_H

#include "buf.h"

/* bitmap: lines * ((width + 7) / 8) bytes. The result is appended to out. */
void kx_jbig_band(const unsigned char *bitmap, int width, int lines, kx_buf_t *out);

#endif
