/*
 * buf.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Growable byte buffer.
 */
#ifndef KXFLM_BUF_H
#define KXFLM_BUF_H

#include <stddef.h>

typedef struct {
    unsigned char *data;
    size_t len, cap;
} kx_buf_t;

void kx_buf_append(kx_buf_t *b, const void *p, size_t n);
void kx_buf_free(kx_buf_t *b);

#endif
