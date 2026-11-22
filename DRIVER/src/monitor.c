/*
 * monitor.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "monitor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "status.h"
#include "usb.h"

#define POLL_SEC 1
#define LOST_LIMIT_SEC 30
#define IDLE_LIMIT_SEC 30

struct kx_monitor {
    kx_usb_t *usb;
    char serial[32];
    int has_serial;
    unsigned long base_counter;
    kx_state_t last_state;
    int last_alert;
    int first_report;
    int level;
    const char *active[KX_MAX_REASONS];
    int n_active;
};

static time_t now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec;
}

static void pause_1s(void)
{
    struct timespec ts = {POLL_SEC, 0};

    nanosleep(&ts, NULL); /* interrupted by the end-of-job signal */
}

static void parse_serial(const char *uri, char *out, size_t n)
{
    const char *p = strstr(uri, "serial=");

    out[0] = 0;
    if (!p)
        return;
    p += 7;
    size_t i = 0;
    while (*p && *p != '&' && i < n - 1)
        out[i++] = *p++;
    out[i] = 0;
}

static int in_list(const char *const *l, int n, const char *r)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(l[i], r))
            return 1;
    return 0;
}

static void append_csv(char *list, size_t size, const char *item)
{
    size_t l = strlen(list);

    snprintf(list + l, size - l, "%s%s", l ? "," : "", item);
}

/* Sends the differences to CUPS: new reasons (+), vanished ones (-), toner, message. */
static void report(kx_monitor_t *m, const kx_status_t *st)
{
    const char *now_r[KX_MAX_REASONS];
    int n = kx_reasons(st, now_r, KX_MAX_REASONS);
    char add[512] = "", del[512] = "";

    for (int i = 0; i < n; i++)
        if (!in_list(m->active, m->n_active, now_r[i]))
            append_csv(add, sizeof add, now_r[i]);
    for (int i = 0; kx_all_reasons[i]; i++) {
        const char *r = kx_all_reasons[i];
        /* on the first report clear everything inactive (leftovers from previous jobs) */
        int was = m->first_report || in_list(m->active, m->n_active, r);

        if (was && !in_list(now_r, n, r))
            append_csv(del, sizeof del, r);
    }
    if (*add)
        fprintf(stderr, "STATE: +%s\n", add);
    if (*del)
        fprintf(stderr, "STATE: -%s\n", del);
    memcpy(m->active, now_r, sizeof now_r[0] * (size_t)n);
    m->n_active = n;

    int level = kx_toner_level(st);
    if (m->first_report || level != m->level)
        fprintf(stderr, "ATTR: marker-colors=#000000 marker-names=Toner marker-types=toner marker-levels=%d\n", level);
    m->level = level;

    int alert = st->state == KX_ATTENTION && st->n_alerts ? st->alerts[0] : 0;

    if (m->first_report || st->state != m->last_state || alert != m->last_alert) {
        if (st->state == KX_ATTENTION && st->n_alerts)
            fprintf(stderr, "INFO: %s\n", kx_alert_text(st->alerts[0]));
        else if (st->state == KX_BUSY)
            fprintf(stderr, "INFO: Printing\n");
        else if (!m->first_report)
            fprintf(stderr, "INFO: Ready\n");
    }
    m->last_state = st->state;
    m->last_alert = alert;
    m->first_report = 0;
}

kx_monitor_t *kx_monitor_start(const char *device_uri)
{
    if (!device_uri || strncmp(device_uri, "usb:", 4))
        return NULL;
    kx_monitor_t *m = calloc(1, sizeof *m);
    kx_status_t st;
    char err[160] = "";

    if (!m)
        return NULL;
    parse_serial(device_uri, m->serial, sizeof m->serial);
    m->has_serial = m->serial[0] != 0;
    m->first_report = 1;
    if (kx_status_read(&m->usb, m->has_serial ? m->serial : NULL, &st, err, sizeof err)) {
        fprintf(stderr, "WARNING: Printer status unavailable (%s), job will not be monitored\n", err);
        free(m);
        return NULL;
    }
    m->base_counter = st.page_counter;
    report(m, &st);
    return m;
}

void kx_monitor_wait(kx_monitor_t *m, unsigned long pages, volatile sig_atomic_t *stop)
{
    time_t lost_since = 0, idle_since = 0;
    kx_status_t st;
    char err[160];

    while (!*stop) {
        if (kx_status_read(&m->usb, m->has_serial ? m->serial : NULL, &st, err, sizeof err)) {
            if (!lost_since)
                lost_since = now();
            if (now() - lost_since >= LOST_LIMIT_SEC) {
                fprintf(stderr, "WARNING: Lost communication with printer (%s), stopping wait\n", err);
                return;
            }
            pause_1s();
            continue;
        }
        lost_since = 0;
        report(m, &st);

        unsigned long printed = (st.page_counter - m->base_counter) & 0xFFFFFF;
        if (st.state == KX_READY && printed >= pages)
            return;

        /* printer idle and the counter is not rising: job lost or print cancelled on the panel */
        int active = st.state != KX_READY || st.host[0] || st.job_source;
        if (active) {
            idle_since = 0;
        } else {
            if (!idle_since)
                idle_since = now();
            if (now() - idle_since >= IDLE_LIMIT_SEC) {
                fprintf(stderr, "WARNING: Printer idle, printed %lu of %lu pages\n", printed, pages);
                return;
            }
        }
        pause_1s();
    }
}

void kx_monitor_finish(kx_monitor_t *m)
{
    if (!m)
        return;
    char del[512] = "";

    for (int i = 0; i < m->n_active; i++) {
        size_t l = strlen(m->active[i]);

        if (l > 6 && !strcmp(m->active[i] + l - 6, "-error"))
            append_csv(del, sizeof del, m->active[i]);
    }
    if (*del)
        fprintf(stderr, "STATE: -%s\n", del);
    kx_usb_close(m->usb);
    free(m);
}
