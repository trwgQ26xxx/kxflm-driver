/*
 * status.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#define _GNU_SOURCE
#include "status.h"

#include <ctype.h>
#include <iconv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* error: requires user intervention (warnings such as 10104, 12111, 40000 do not) */
static const struct { int code; int error; const char *text; } alerts[] = {
    {10001, 0, "Ready"},
    {10033, 0, "Busy"},
    {10090, 0, "Document in memory"},
    {10104, 0, "Toner low"},
    {12111, 0, "Paper low (warning)"},
    {40000, 0, "Power saving"},
    {40251, 1, "Toner empty"},
    {40300, 1, "Replace drum"},
    {40306, 1, "Check drum"},
    {40401, 1, "Cover open"},
    {41190, 1, "Out of paper"},
    {42312, 1, "Paper jam"},
    {42632, 1, "Paper jam"},
    {50011, 1, "Call service 3"},
    {50127, 1, "Call service 2"},
    {50130, 1, "Call service 1"},
    {50185, 1, "Low temperature"},
    {63011, 1, "Call service 4"},
    {63014, 1, "Replace drum"},
    {63020, 1, "Drum heavily worn"},
    {63240, 0, "Check document"},
    {63273, 0, "Remove document"},
    {63400, 0, "Modem error"},
    {64011, 0, "Check memory"},
    {64012, 0, "Warming up"},
    {64201, 0, "PC error or busy"},
    {64401, 0, "Receive memory full"},
    {64402, 0, "Redial finished"},
    {64403, 0, "Transmission error"},
    {64404, 0, "No fax connection"},
    {64405, 0, "Memory full"},
    {64406, 0, "Check paper"},
    {64601, 0, "Memory full"},
};

const char *kx_alert_text(int code)
{
    for (size_t i = 0; i < sizeof alerts / sizeof alerts[0]; i++)
        if (alerts[i].code == code)
            return alerts[i].text;
    return "(no description)";
}

static int is_error_alert(int code)
{
    for (size_t i = 0; i < sizeof alerts / sizeof alerts[0]; i++)
        if (alerts[i].code == code)
            return alerts[i].error;
    return 0;
}

const char *kx_state_name(kx_state_t s)
{
    switch (s) {
    case KX_READY: return "ready";
    case KX_BUSY: return "busy";
    case KX_ATTENTION: return "attention";
    default: return "unknown";
    }
}

/* CP1250 text field (ends at NUL, edge spaces trimmed) -> UTF-8. */
static void text_field(const unsigned char *src, size_t n, char *dst, size_t dstsz)
{
    char tmp[64];
    size_t len = 0;

    while (len < n && len < sizeof tmp - 1 && src[len])
        tmp[len] = (char)src[len], len++;
    tmp[len] = 0;
    char *s = tmp;
    while (*s == ' ')
        s++;
    len = strlen(s);
    while (len && s[len - 1] == ' ')
        s[--len] = 0;

    dst[0] = 0;
    iconv_t cd = iconv_open("UTF-8", "CP1250");
    if (cd != (iconv_t)-1) {
        char *in = s, *out = dst;
        size_t inleft = len, outleft = dstsz - 1;

        if (iconv(cd, &in, &inleft, &out, &outleft) != (size_t)-1) {
            *out = 0;
            iconv_close(cd);
            return;
        }
        iconv_close(cd);
    }
    size_t i = 0;
    for (; i < dstsz - 1 && s[i]; i++)
        dst[i] = (s[i] & 0x80) ? '?' : s[i];
    dst[i] = 0;
}

static int has_alert(const kx_status_t *st, int code)
{
    for (int i = 0; i < st->n_alerts; i++)
        if (st->alerts[i] == code)
            return 1;
    return 0;
}

const char *const kx_all_reasons[] = {
    "media-jam-error", "cover-open-error", "media-empty-error", "media-low-warning",
    "toner-empty-error", "toner-low-warning", "opc-life-over-error", "opc-near-eol-warning",
    "other-error", NULL,
};

static void add_reason(const char **out, int *n, int max, const char *r)
{
    for (int i = 0; i < *n; i++)
        if (!strcmp(out[i], r))
            return;
    if (*n < max)
        out[(*n)++] = r;
}

int kx_reasons(const kx_status_t *st, const char **out, int max)
{
    int n = 0;

    for (int i = 0; i < st->n_alerts; i++) {
        int c = st->alerts[i];

        switch (c) {
        case 42312: case 42632: add_reason(out, &n, max, "media-jam-error"); break;
        case 40401: add_reason(out, &n, max, "cover-open-error"); break;
        case 41190: add_reason(out, &n, max, "media-empty-error"); break;
        case 12111: add_reason(out, &n, max, "media-low-warning"); break;
        case 40251: add_reason(out, &n, max, "toner-empty-error"); break;
        case 10104: add_reason(out, &n, max, "toner-low-warning"); break;
        case 40300: case 63014: case 63020: add_reason(out, &n, max, "opc-life-over-error"); break;
        case 40306: add_reason(out, &n, max, "opc-near-eol-warning"); break;
        default:
            if (is_error_alert(c))
                add_reason(out, &n, max, "other-error");
        }
    }
    if (st->toner_byte == 0)
        add_reason(out, &n, max, "toner-empty-error");
    /* [165]=5 (down) without a recognised alert */
    if (st->devstatus == 5 && !n)
        add_reason(out, &n, max, "other-error");
    return n;
}

int kx_toner_level(const kx_status_t *st)
{
    return st->toner_byte == 0 ? 0 : -3;
}

int kx_status_from_record(const unsigned char *rec, size_t len, kx_status_t *st)
{
    memset(st, 0, sizeof *st);
    if (len < KX_REC_MIN)
        return -1;
    memcpy(st->rec, rec, len < sizeof st->rec ? len : sizeof st->rec);

    const unsigned char *r = st->rec;
    int n = r[20];
    st->n_alerts = n < KX_MAX_ALERTS ? n : KX_MAX_ALERTS;
    for (int i = 0; i < st->n_alerts; i++)
        st->alerts[i] = (r[21 + 2 * i] << 8) | r[22 + 2 * i];
    st->devstatus = r[165];
    st->prnstatus = r[166];
    st->toner_byte = r[79];
    st->job_source = r[108];
    st->page_counter = ((unsigned long)r[76] << 16) | (r[77] << 8) | r[78];
    text_field(r + 63, 7, st->firmware, sizeof st->firmware);
    text_field(r + 96, 12, st->serial, sizeof st->serial);
    text_field(r + 132, 16, st->lcd1, sizeof st->lcd1);
    text_field(r + 148, 16, st->lcd2, sizeof st->lcd2);
    if (len > 167)
        text_field(r + 167, len >= 183 ? 16 : len - 167, st->host, sizeof st->host);

    int error = st->devstatus == 5;
    for (int i = 0; i < st->n_alerts; i++)
        error |= is_error_alert(st->alerts[i]);
    if (error)
        st->state = KX_ATTENTION;
    else if (st->prnstatus == 4 || st->prnstatus == 5 || has_alert(st, 10033) || has_alert(st, 64012))
        st->state = KX_BUSY;
    else if (st->prnstatus == 3 || has_alert(st, 10001))
        st->state = KX_READY;
    else
        st->state = KX_UNKNOWN;
    return 0;
}

static int b64val(int c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* Returns the decoded block length, or -1 if it is not valid base64. */
static long b64decode(const unsigned char *s, size_t n, unsigned char *out)
{
    while (n && (s[n - 1] == ';' || isspace(s[n - 1])))
        n--;
    if (!n || n % 4)
        return -1;
    long o = 0;
    for (size_t i = 0; i < n; i += 4) {
        int v[4], pad = 0;
        for (int j = 0; j < 4; j++) {
            if (s[i + j] == '=' && i + 4 == n && j >= 2) {
                v[j] = 0;
                pad++;
            } else if ((v[j] = b64val(s[i + j])) < 0 || pad) {
                return -1;
            }
        }
        out[o++] = (unsigned char)((v[0] << 2) | (v[1] >> 4));
        if (pad < 2)
            out[o++] = (unsigned char)((v[1] << 4) | (v[2] >> 2));
        if (pad < 1)
            out[o++] = (unsigned char)((v[2] << 6) | v[3]);
    }
    return o;
}

int kx_status_from_device_id(const unsigned char *data, size_t len, kx_status_t *st)
{
    static const char tag[] = "VSTATUS:";
    size_t n;

    if (len < 2)
        return -1;
    n = ((size_t)data[0] << 8) | data[1];
    if (n < 2 || n > len)
        n = len;
    data += 2;
    n -= 2;

    const unsigned char *p = memmem(data, n, tag, sizeof tag - 1);
    if (!p)
        return -1;
    p += sizeof tag - 1;
    size_t tail = (size_t)(data + n - p);
    unsigned char dec[768];

    if (tail <= 1024 && tail * 3 / 4 <= sizeof dec) {
        long m = b64decode(p, tail, dec);
        if (m >= KX_REC_MIN)
            return kx_status_from_record(dec, (size_t)m, st);
    }
    return kx_status_from_record(p, tail, st);
}

int kx_status_read(kx_usb_t **u, const char *serial, kx_status_t *st, char *err, size_t errsz)
{
    unsigned char buf[1024];

    if (!*u && !(*u = kx_usb_open(serial, err, errsz)))
        return -1;
    long n = kx_usb_device_id(*u, buf, sizeof buf, err, errsz);

    if (n < 0 || kx_status_from_device_id(buf, (size_t)n, st)) {
        if (n >= 0)
            snprintf(err, errsz, "no VSTATUS in Device ID");
        kx_usb_close(*u);
        *u = NULL;
        return -1;
    }
    return 0;
}
