/*
 * JanOS companion console protocol: the pure, transport-free core.
 *
 * JanOS (the ESP32-C5 radio board) runs an esp_console line REPL. Replies are newline
 * terminated text. Machine-readable lines are token-prefixed:
 *
 *     [NRF_ESB] addr=A1B2C3D4E5 ch=42 rate=2M dev=mouse
 *     [SUBGHZ_RX] proto=princeton bits=24 key=0xABC123
 *     [ZIG] END
 *
 * and human lines ("SUCCESS: ...", a bare prompt, interleaved ESP-IDF logs) also arrive.
 * A failed command prints "Command returned non-zero error code: 0x1 (ERROR)"; a radio-lease
 * refusal prints a [WFACTL1] JSON line with "code":"busy".
 *
 * Everything here is pure C with no ESP-IDF dependency so tests/host can cover it. The UART
 * transport and the live request/response machinery live in janos.c.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JANOS_TOKEN_MAX 24      /* longest token seen is ~16 chars; headroom */

typedef enum {
    JANOS_LINE_TEXT = 0,        /* a plain line (human message, log, prompt) */
    JANOS_LINE_TOKEN,           /* a "[TOKEN] ..." machine line */
} janos_line_kind_t;

typedef struct {
    janos_line_kind_t kind;
    char token[JANOS_TOKEN_MAX];    /* "NRF_ESB" (no brackets); "" for TEXT */
    const char *rest;               /* after "[TOKEN] " for TOKEN; whole line for TEXT.
                                       Points into the caller's line buffer. */
} janos_line_t;

/*
 * Classify one line (already stripped of CR/LF). Always returns true and fills *out. A line
 * of the exact form "[WORD]" or "[WORD] rest..." where WORD is non-empty and fits is a TOKEN;
 * anything else (including "[not a token because of a space inside]") is TEXT.
 */
bool janos_parse_line(const char *line, janos_line_t *out);

/*
 * From a "key=val key2=val2 ..." remainder, copy the value of `key` into val (NUL
 * terminated, never overflowing val_sz). A value runs to the next space or end of string.
 * Matches only whole keys (so "ch" does not match inside "much=3"). Returns true if found.
 */
bool janos_kv(const char *rest, const char *key, char *val, size_t val_sz);

/* The value of `key` parsed as a base-0 long (so 0x.. hex works); def if absent/unparsable. */
long janos_kv_int(const char *rest, const char *key, long def);

/* The esp_console failure marker: "Command returned non-zero error code: 0x.. (...)". */
bool janos_is_error_line(const char *line);

/* A radio-lease / admission refusal: a [WFACTL1] (or similar) JSON line with "code":"busy". */
bool janos_is_busy_line(const char *line);

/*
 * Line splitter with echo/ANSI hygiene. Feed arbitrary byte chunks; for every complete line
 * (terminated by '\n') it strips a trailing '\r', removes ANSI CSI/escape sequences and other
 * control bytes, and calls cb(line, ctx) with a NUL-terminated line (possibly empty). A line
 * longer than the buffer is truncated and still delivered once, with overflow flagged.
 *
 * It does not itself drop echoed command lines; a caller that wants to suppress its own echo
 * can compare against the last command it sent.
 */
typedef struct {
    char buf[320];
    size_t len;
    bool overflow;      /* current line overflowed the buffer */
    int esc_state;      /* ANSI escape machine: 0 normal, 1 saw ESC, 2 in CSI */
} janos_linebuf_t;

typedef void (*janos_line_cb_t)(const char *line, void *ctx);

void janos_linebuf_reset(janos_linebuf_t *st);
void janos_linebuf_feed(janos_linebuf_t *st, const char *data, size_t n,
                        janos_line_cb_t cb, void *ctx);

#ifdef __cplusplus
}
#endif
