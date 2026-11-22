/*
 * band.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "band.h"

#include <jbig.h>

static void out_cb(unsigned char *start, size_t len, void *file)
{
    kx_buf_append((kx_buf_t *)file, start, len);
}

void kx_jbig_band(const unsigned char *bitmap, int width, int lines, kx_buf_t *out)
{
    struct jbg_enc_state s;
    unsigned char *planes[1] = {(unsigned char *)bitmap};

    jbg_enc_init(&s, (unsigned long)width, (unsigned long)lines, 1, planes, out_cb, out);
    jbg_enc_layers(&s, 0);
    jbg_enc_options(&s, 0, JBG_TPBON | JBG_LRLTWO, (unsigned long)lines, 16, 0);
    jbg_enc_out(&s);
    jbg_enc_free(&s);
}
