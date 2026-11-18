/*
 * Internal: the companion link transport backend interface. janos.c is a thin facade over
 * one backend chosen at start from the comp_link setting:
 *   usb   USB-A host CDC-ACM to the companion's USB-serial bridge (default; the real rig)
 *   uart  a hardware UART on the Tab5 (Grove), for a rewired/direct companion
 *
 * A backend only moves bytes. Framing/parsing is in janos_proto.c; presence, RX ownership
 * and the TX lock are in the facade (janos.c), shared by both backends.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    const char *name;
    esp_err_t (*start)(void);
    void (*stop)(void);
    /* Read up to sz bytes, waiting at most to_ms. >0 bytes, 0 timeout, <0 not ready/error. */
    int (*read)(void *buf, size_t sz, uint32_t to_ms);
    void (*write)(const char *data, size_t n);
    void (*flush_input)(void);
    bool (*ready)(void);
    const char *(*desc)(void);
} janos_backend_t;

extern const janos_backend_t janos_uart_backend;
extern const janos_backend_t janos_usb_backend;
