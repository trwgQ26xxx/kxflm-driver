/*
 * monitor.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Printer monitor for the CUPS filter: reports status (STATE:/ATTR:/INFO:) and waits for the print to finish.
 * Reads via libusb (no claim), so it works in parallel with the usb backend.
 */
#ifndef KXFLM_MONITOR_H
#define KXFLM_MONITOR_H

#include <signal.h>

typedef struct kx_monitor kx_monitor_t;

/* device_uri (DEVICE_URI variable): only "usb:..." (serial number from "serial="). Returns NULL when
 * monitoring is not possible (other backend, no permissions, no printer) - the job
 * then proceeds without waiting. Reads the initial state and the page counter. */
kx_monitor_t *kx_monitor_start(const char *device_uri);

/* Waits until the counter grows by pages and the printer returns to the ready state. Polls the
 * status every second and reports changes. Also ends after losing communication (30 s), after 30 s
 * of printer idleness without counter growth, or when *stop != 0. */
void kx_monitor_wait(kx_monitor_t *m, unsigned long pages, volatile sig_atomic_t *stop);

/* Clears error reasons (-error) and closes. */
void kx_monitor_finish(kx_monitor_t *m);

#endif
