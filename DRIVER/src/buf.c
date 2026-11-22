/*
 * buf.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "buf.h"

#include <stdlib.h>
#include <string.h>

void kx_buf_append(kx_buf_t *b, const void *p, size_t n)
{
    if (b->len + n > b->cap) {
        size_t cap = b->cap ? b->cap : 4096;
        while (cap < b->len + n)
            cap *= 2;
        unsigned char *d = realloc(b->data, cap);
        if (!d)
            abort();
        b->data = d;
        b->cap = cap;
    }
    memcpy(b->data + b->len, p, n);
    b->len += n;
}

void kx_buf_free(kx_buf_t *b)
{
    free(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}
