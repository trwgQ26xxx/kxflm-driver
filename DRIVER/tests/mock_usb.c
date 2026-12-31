/*
 * mock_usb.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Mock of usb.c for the monitor test: successive GET_DEVICE_ID responses from the KX_MOCK_SEQ file
 * (one line = hex record or "ERR"; the last line repeats forever).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/usb.h"

struct kx_usb { FILE *f; char last[1024]; };

kx_usb_t *kx_usb_open(const char *serial, char *err, size_t errsz)
{
    (void)serial;
    static struct kx_usb u;
    if (!u.f && !(u.f = fopen(getenv("KX_MOCK_SEQ"), "r"))) {
        snprintf(err, errsz, "KX_MOCK_SEQ missing");
        return NULL;
    }
    return &u;
}

long kx_usb_device_id(kx_usb_t *u, unsigned char *buf, size_t bufsz, char *err, size_t errsz)
{
    char line[1024];

    if (fgets(line, sizeof line, u->f))
        strcpy(u->last, line);
    else
        strcpy(line, u->last);
    if (!strncmp(line, "ERR", 3)) {
        snprintf(err, errsz, "GET_DEVICE_ID: mock");
        return -1;
    }
    size_t n = strlen(line) / 2, o = 2;
    memcpy(buf + o, "MFG:Panasonic;VSTATUS:", 22);
    o += 22;
    for (size_t i = 0; i + 1 < n * 2 && line[2 * i] != '\n' && o < bufsz; i++) {
        unsigned v;
        if (sscanf(line + 2 * i, "%2x", &v) != 1)
            break;
        buf[o++] = (unsigned char)v;
    }
    buf[0] = (unsigned char)(o >> 8);
    buf[1] = (unsigned char)o;
    return (long)o;
}

void kx_usb_close(kx_usb_t *u) { (void)u; }
