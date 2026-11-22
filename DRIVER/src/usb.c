/*
 * usb.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "usb.h"

#include <libusb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VID 0x04DA
#define PID 0x0F03
#define USB_CLASS_PRINTER 7

struct kx_usb {
    libusb_context *ctx;
    libusb_device_handle *h;
    int config_index, iface, alt;
};

static void set_err(char *err, size_t n, const char *what, int rc)
{
    const char *hint = rc == LIBUSB_ERROR_ACCESS ? " (permission denied: udev rule, see data/70-kxflm651.rules)" : "";
    snprintf(err, n, "%s: %s%s", what, libusb_error_name(rc), hint);
}

static int find_printer_iface(libusb_device *dev, struct kx_usb *u)
{
    struct libusb_config_descriptor *cfg;

    if (libusb_get_active_config_descriptor(dev, &cfg))
        return -1;
    for (int i = 0; i < cfg->bNumInterfaces; i++) {
        const struct libusb_interface *ifc = &cfg->interface[i];
        for (int a = 0; a < ifc->num_altsetting; a++) {
            const struct libusb_interface_descriptor *d = &ifc->altsetting[a];
            if (d->bInterfaceClass == USB_CLASS_PRINTER) {
                u->iface = d->bInterfaceNumber;
                u->alt = d->bAlternateSetting;
                u->config_index = cfg->bConfigurationValue - 1;
                libusb_free_config_descriptor(cfg);
                return 0;
            }
        }
    }
    libusb_free_config_descriptor(cfg);
    return -1;
}

kx_usb_t *kx_usb_open(const char *serial, char *err, size_t errsz)
{
    struct kx_usb *u = calloc(1, sizeof *u);
    libusb_device **list;
    int rc;

    if (!u)
        return NULL;
    if ((rc = libusb_init(&u->ctx))) {
        set_err(err, errsz, "libusb_init", rc);
        free(u);
        return NULL;
    }
    ssize_t n = libusb_get_device_list(u->ctx, &list);
    int found = 0, last_rc = 0;

    for (ssize_t i = 0; i < n && !found; i++) {
        struct libusb_device_descriptor dd;

        if (libusb_get_device_descriptor(list[i], &dd) || dd.idVendor != VID || dd.idProduct != PID)
            continue;
        if (find_printer_iface(list[i], u))
            continue;
        if ((rc = libusb_open(list[i], &u->h))) {
            last_rc = rc;
            continue;
        }
        if (serial) {
            unsigned char s[64] = "";
            libusb_get_string_descriptor_ascii(u->h, dd.iSerialNumber, s, sizeof s);
            if (strcmp((char *)s, serial)) {
                libusb_close(u->h);
                u->h = NULL;
                continue;
            }
        }
        found = 1;
    }
    libusb_free_device_list(list, 1);
    if (!found) {
        if (last_rc)
            set_err(err, errsz, "libusb_open", last_rc);
        else
            snprintf(err, errsz, "printer not found %04x:%04x%s%s", VID, PID,
                     serial ? " with serial " : "", serial ? serial : "");
        libusb_exit(u->ctx);
        free(u);
        return NULL;
    }
    return u;
}

long kx_usb_device_id(kx_usb_t *u, unsigned char *buf, size_t bufsz, char *err, size_t errsz)
{
    /* GET_DEVICE_ID: 0xA1, bRequest 0, wValue = configuration index, wIndex = (interface << 8) | alt */
    int rc = libusb_control_transfer(u->h, 0xA1, 0, (uint16_t)u->config_index,
                                     (uint16_t)((u->iface << 8) | u->alt), buf, (uint16_t)bufsz, 2000);
    if (rc < 0) {
        set_err(err, errsz, "GET_DEVICE_ID", rc);
        return -1;
    }
    return rc;
}

void kx_usb_close(kx_usb_t *u)
{
    if (!u)
        return;
    libusb_close(u->h);
    libusb_exit(u->ctx);
    free(u);
}
