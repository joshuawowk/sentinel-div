/*
 * The live link to the JanOS companion radio board (ESP32-C5) over a hardware UART.
 *
 * janos.c owns the UART driver: it installs it once, sends command lines, and hands raw RX
 * bytes to whoever is reading. Line splitting and [TOKEN] parsing are in janos_proto.c; the
 * per-screen reader task that ties them together is div_reader in screen.h.
 *
 * Pins and baud are run-time settings (comp_tx, comp_rx, comp_baud), defaulting to the
 * Kconfig values (the Tab5 Grove port, 115200). See docs/div/design.md.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Install the companion UART driver from settings. Idempotent. */
esp_err_t janos_start(void);
/* Remove the driver (app exit). */
void janos_stop(void);
/* True once the driver is installed. */
bool janos_ready(void);

/* A short human description of the link: "UART1 TX53 RX54 @115200". */
const char *janos_link_desc(void);

/* Read up to `sz` RX bytes, waiting at most `to_ms`. Returns bytes read (0 on timeout, <0 on
 * error). Updates the last-RX timestamp used by janos_present(). */
int janos_read(void *buf, size_t sz, uint32_t to_ms);

/* Drop buffered RX (before issuing a fresh command whose reply must not mix with stale). */
void janos_flush_input(void);

/* Send a raw command line; "\r\n" is appended. Thread-safe against other senders. */
void janos_sendf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void janos_send_raw(const char *data, size_t n);

/* Convenience stops. */
void janos_stop_ops(void);      /* "stop"        — Wi-Fi / nRF24 / BLE / 802.15.4 */
void janos_subghz_stop(void);   /* "subghz_stop" — CC1101 */

/* RX ownership. There is one companion RX byte stream and one consumer may read it at a time.
 * A screen's reader task holds it for as long as the tool is open (acquire/release); the
 * console `comp` command and the presence heartbeat take it only briefly. */
void janos_rx_acquire(void);    /* screen reader: claim the stream for the tool's lifetime */
void janos_rx_release(void);
bool janos_rx_busy(void);       /* a screen reader currently owns the RX stream */

/* Brief exclusive use (the console `comp` command). Returns false at once if a screen tool
 * owns the stream; otherwise waits up to to_ms for a heartbeat probe to finish. Pair a true
 * return with janos_rx_unclaim(). */
bool janos_rx_claim(uint32_t to_ms);
void janos_rx_unclaim(void);

/* Milliseconds since the last RX byte (UINT32_MAX if never). */
uint32_t janos_since_rx_ms(void);
/* A line has been heard from the companion within the last few seconds. */
bool janos_present(void);
/* The reader records that a given token/line was seen (presence, pong). Called by readers. */
void janos_note_rx(void);

#ifdef __cplusplus
}
#endif
