/*
 * kxflm-status.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * kxflm-status - read the status of a Panasonic KX-FLM651/653.
 *
 * kxflm-status                 one-shot read (text)
 * kxflm-status -j              JSON
 * kxflm-status -w 2            read every 2 s, print changes only (Ctrl+C quits)
 * kxflm-status -s SERIAL       select printer by serial number
 * kxflm-status --hex HEX       decode a record from the log (no printer needed)
 *
 * Exit code: 0 ready, 1 busy, 2 needs attention (jam, cover, out of paper/toner),
 * 3 no communication, 4 unknown state.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "status.h"
#include "usb.h"

static const char *job_name(int v)
{
    return v == 0 ? "none" : v == 0x20 ? "PC print" : v == 1 ? "copy" : "other";
}

static const char *toner_name(int v)
{
    return v == 0xFD ? "present" : v == 0 ? "empty" : "?";
}

static void json_str(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            printf("\\%c", *s);
        else if ((unsigned char)*s < 0x20)
            printf("\\u%04x", *s);
        else
            putchar(*s);
    }
    putchar('"');
}

static void print_text(const kx_status_t *st)
{
    printf("State:     %s\n", kx_state_name(st->state));
    printf("Alerts:   ");
    if (!st->n_alerts)
        printf(" none");
    for (int i = 0; i < st->n_alerts; i++)
        printf(" %d (%s)%s", st->alerts[i], kx_alert_text(st->alerts[i]), i + 1 < st->n_alerts ? "," : "");
    printf("\nLCD:       \"%s\" | \"%s\"\n", st->lcd1, st->lcd2);
    printf("Toner:     %s (0x%02x)\n", toner_name(st->toner_byte), st->toner_byte);
    printf("Counter:   %lu\n", st->page_counter);
    printf("Job:       %s%s%s\n", job_name(st->job_source), st->host[0] ? ", host " : "", st->host);
    const char *rs[KX_MAX_REASONS];
    int nr = kx_reasons(st, rs, KX_MAX_REASONS);
    printf("CUPS:     ");
    if (!nr)
        printf(" none");
    for (int i = 0; i < nr; i++)
        printf(" %s", rs[i]);
    printf("\nDevice:    [165]=%d [166]=%d, firmware %s, nr %s\n", st->devstatus, st->prnstatus,
           st->firmware, st->serial);
}

static void print_json(const kx_status_t *st)
{
    printf("{\"state\":\"%s\",\"alerts\":[", kx_state_name(st->state));
    for (int i = 0; i < st->n_alerts; i++) {
        printf("%s{\"code\":%d,\"text\":", i ? "," : "", st->alerts[i]);
        json_str(kx_alert_text(st->alerts[i]));
        putchar('}');
    }
    printf("],\"lcd\":[");
    json_str(st->lcd1);
    putchar(',');
    json_str(st->lcd2);
    printf("],\"toner\":\"%s\",\"page_counter\":%lu,\"job_source\":\"%s\",\"host\":", toner_name(st->toner_byte),
           st->page_counter, job_name(st->job_source));
    json_str(st->host);
    const char *rs[KX_MAX_REASONS];
    int nr = kx_reasons(st, rs, KX_MAX_REASONS);
    printf(",\"reasons\":[");
    for (int i = 0; i < nr; i++)
        printf("%s\"%s\"", i ? "," : "", rs[i]);
    printf("],\"devstatus\":%d,\"prnstatus\":%d,\"firmware\":", st->devstatus, st->prnstatus);
    json_str(st->firmware);
    printf(",\"serial\":");
    json_str(st->serial);
    printf("}\n");
}

static int exit_code(const kx_status_t *st)
{
    switch (st->state) {
    case KX_READY: return 0;
    case KX_BUSY: return 1;
    case KX_ATTENTION: return 2;
    default: return 4;
    }
}

static int from_hex(const char *hex, kx_status_t *st)
{
    size_t n = strlen(hex) / 2;
    unsigned char *rec = malloc(n ? n : 1);

    for (size_t i = 0; i < n; i++) {
        unsigned v;
        if (sscanf(hex + 2 * i, "%2x", &v) != 1) {
            free(rec);
            return -1;
        }
        rec[i] = (unsigned char)v;
    }
    int rc = kx_status_from_record(rec, n, st);
    free(rec);
    return rc;
}

int main(int argc, char **argv)
{
    int json = 0;
    double watch = 0;
    const char *serial = NULL, *hex = NULL;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-j"))
            json = 1;
        else if (!strcmp(argv[i], "-w") && i + 1 < argc)
            watch = atof(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc)
            serial = argv[++i];
        else if (!strcmp(argv[i], "--hex") && i + 1 < argc)
            hex = argv[++i];
        else {
            fprintf(stderr, "Usage: %s [-j] [-w sec] [-s serial] [--hex record]\n", argv[0]);
            return 3;
        }
    }

    kx_status_t st;
    if (hex) {
        if (from_hex(hex, &st)) {
            fprintf(stderr, "Invalid or too short record\n");
            return 3;
        }
        json ? print_json(&st) : print_text(&st);
        return exit_code(&st);
    }

    char err[160] = "";
    unsigned char prev[192];
    int have_prev = 0, rc = 3;
    kx_usb_t *u = NULL;

    for (;;) {
        if (kx_status_read(&u, serial, &st, err, sizeof err)) {
            fprintf(stderr, "ERROR: %s\n", err);
            rc = 3;
        } else {
            rc = exit_code(&st);
            if (!have_prev || memcmp(prev, st.rec, sizeof prev)) {
                if (watch && !json) {
                    time_t t = time(NULL);
                    char ts[32];

                    strftime(ts, sizeof ts, "%H:%M:%S", localtime(&t));
                    printf("--- %s\n", ts);
                }
                json ? print_json(&st) : print_text(&st);
                fflush(stdout);
                memcpy(prev, st.rec, sizeof prev);
                have_prev = 1;
            }
        }
        if (watch <= 0)
            break;
        usleep((useconds_t)(watch * 1e6));
    }
    kx_usb_close(u);
    return rc;
}
