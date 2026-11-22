/*
 * usb.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * GET_DEVICE_ID read via libusb (USB printer class request on interface 1).
 * Does not claim the interface, so it works in parallel with the CUPS usb backend.
 */
#ifndef KXFLM_USB_H
#define KXFLM_USB_H

#include <stddef.h>

typedef struct kx_usb kx_usb_t;

/* serial = NULL: first printer 04da:0f03. Returns NULL and writes a message to err. */
kx_usb_t *kx_usb_open(const char *serial, char *err, size_t errsz);

/* Returns the response length (with 2 length bytes at the start) or -1. */
long kx_usb_device_id(kx_usb_t *u, unsigned char *buf, size_t bufsz, char *err, size_t errsz);

void kx_usb_close(kx_usb_t *u);

#endif
