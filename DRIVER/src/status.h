/*
 * status.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Panasonic KX-FLM651/653 status decoder. */
#ifndef KXFLM_STATUS_H
#define KXFLM_STATUS_H

#include <stddef.h>

#include "usb.h"

typedef enum {
    KX_UNKNOWN = 0,
    KX_READY,     /* [166]=3 / alert 10001 */
    KX_BUSY,      /* [166]=4 / alert 10033 (printing, copying), also warming up */
    KX_ATTENTION  /* needs the user: paper jam, cover, out of paper/toner, service */
} kx_state_t;

#define KX_MAX_ALERTS 20
#define KX_REC_MIN 167

typedef struct {
    unsigned char rec[192];     /* record padded with zeros */
    kx_state_t state;
    int n_alerts;
    int alerts[KX_MAX_ALERTS];
    int devstatus;              /* [165]: 2 = ok, 5 = down */
    int prnstatus;              /* [166]: 3 idle, 4 printing, 1 other (jam) */
    int toner_byte;             /* [79]: 0xFD = present, 0 = empty */
    int job_source;             /* [108]: 0 none, 0x20 PC, 1 copy */
    unsigned long page_counter; /* [76..78] printed page counter */
    char firmware[8];
    char serial[13];
    char lcd1[40], lcd2[40];    /* UTF-8 */
    char host[40];              /* UTF-8, host name of the last job */
} kx_status_t;

/* Record (bytes after "VSTATUS:") -> status. 0, or -1 if the record is too short. */
int kx_status_from_record(const unsigned char *rec, size_t len, kx_status_t *st);

/* GET_DEVICE_ID response (2 length bytes BE + IEEE1284 text) -> status.
 * Handles a raw record (FL0) and base64 (FL1). */
int kx_status_from_device_id(const unsigned char *data, size_t len, kx_status_t *st);

/* Reads the status over USB. *u == NULL opens the printer (serial or NULL = first one);
 * on failure the handle is closed and set to NULL, so the next call reopens it. 0 or -1 with err filled. */
int kx_status_read(kx_usb_t **u, const char *serial, kx_status_t *st, char *err, size_t errsz);

/* CUPS printer-state-reasons for the status. Returns the number written
 * (no duplicates, pointers to constant strings). */
#define KX_MAX_REASONS 16
int kx_reasons(const kx_status_t *st, const char **out, int max);

/* All reasons kx_reasons may return (for clearing stale ones). */
extern const char *const kx_all_reasons[];

/* Toner marker-levels: 0 empty, -3 present (level unknown). */
int kx_toner_level(const kx_status_t *st);

const char *kx_alert_text(int code);   /* description (UTF-8) or "(no description)" */
const char *kx_state_name(kx_state_t s);

#endif
