/* JanOS companion console protocol: pure parsing core. See janos_proto.h. */
#include "janos_proto.h"
#include <stdlib.h>
#include <string.h>

bool janos_parse_line(const char *line, janos_line_t *out)
{
    out->kind = JANOS_LINE_TEXT;
    out->token[0] = '\0';
    out->rest = line;
    if (!line || line[0] != '[') {
        return true;
    }
    const char *close = strchr(line, ']');
    if (!close) {
        return true;                    /* no ']' -> plain text */
    }
    size_t tlen = (size_t)(close - (line + 1));
    if (tlen == 0 || tlen >= JANOS_TOKEN_MAX) {
        return true;                    /* empty or over-long -> text */
    }
    for (size_t i = 0; i < tlen; i++) {
        char c = line[1 + i];
        if (c == ' ' || c == '[') {
            return true;                /* a space/bracket inside -> not a token */
        }
    }
    memcpy(out->token, line + 1, tlen);
    out->token[tlen] = '\0';
    out->kind = JANOS_LINE_TOKEN;
    const char *rest = close + 1;
    if (*rest == ' ') {
        rest++;                         /* skip the single separating space */
    }
    out->rest = rest;
    return true;
}

bool janos_kv(const char *rest, const char *key, char *val, size_t val_sz)
{
    if (val_sz == 0) {
        return false;
    }
    val[0] = '\0';
    if (!rest || !key) {
        return false;
    }
    size_t klen = strlen(key);
    if (klen == 0) {
        return false;
    }
    const char *p = rest;
    while (*p) {
        while (*p == ' ') {
            p++;
        }
        if (!*p) {
            break;
        }
        const char *tokstart = p;
        const char *eq = NULL;
        const char *q = p;
        while (*q && *q != ' ') {
            if (*q == '=' && !eq) {
                eq = q;
            }
            q++;
        }
        if (eq) {
            size_t thisklen = (size_t)(eq - tokstart);
            if (thisklen == klen && strncmp(tokstart, key, klen) == 0) {
                size_t vlen = (size_t)(q - (eq + 1));
                if (vlen >= val_sz) {
                    vlen = val_sz - 1;
                }
                memcpy(val, eq + 1, vlen);
                val[vlen] = '\0';
                return true;
            }
        }
        p = q;
    }
    return false;
}

long janos_kv_int(const char *rest, const char *key, long def)
{
    char v[32];
    if (!janos_kv(rest, key, v, sizeof(v)) || v[0] == '\0') {
        return def;
    }
    char *end = NULL;
    long n = strtol(v, &end, 0);
    if (end == v) {
        return def;
    }
    return n;
}

bool janos_is_error_line(const char *line)
{
    return line && strstr(line, "Command returned non-zero error code") != NULL;
}

bool janos_is_busy_line(const char *line)
{
    if (!line) {
        return false;
    }
    /* The admission layer prints a JSON line carrying "code":"busy" (reason radio_lease /
     * command_in_progress / wifi_analyzer). Tolerate optional spaces around the colon. */
    return strstr(line, "\"code\":\"busy\"") != NULL ||
           strstr(line, "\"code\": \"busy\"") != NULL;
}

void janos_linebuf_reset(janos_linebuf_t *st)
{
    st->len = 0;
    st->overflow = false;
    st->esc_state = 0;
}

static void emit(janos_linebuf_t *st, janos_line_cb_t cb, void *ctx)
{
    st->buf[st->len < sizeof(st->buf) ? st->len : sizeof(st->buf) - 1] = '\0';
    cb(st->buf, ctx);
    st->len = 0;
    st->overflow = false;
}

void janos_linebuf_feed(janos_linebuf_t *st, const char *data, size_t n,
                        janos_line_cb_t cb, void *ctx)
{
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)data[i];

        /* ANSI/escape hygiene: linenoise echoes input and probes the terminal. */
        if (st->esc_state == 1) {               /* saw ESC */
            st->esc_state = (c == '[') ? 2 : 0; /* CSI if '[', else a 2-byte ESC seq */
            continue;
        }
        if (st->esc_state == 2) {               /* inside CSI: ends on a final byte */
            if (c >= 0x40 && c <= 0x7e) {
                st->esc_state = 0;
            }
            continue;
        }
        if (c == 0x1b) {                        /* ESC */
            st->esc_state = 1;
            continue;
        }

        if (c == '\n') {
            emit(st, cb, ctx);
            continue;
        }
        if (c == '\r') {
            continue;                           /* strip CR (CRLF or bare CR) */
        }
        if (c < 0x20 || c == 0x7f) {
            continue;                           /* drop other control bytes */
        }
        if (st->len < sizeof(st->buf) - 1) {
            st->buf[st->len++] = (char)c;
        } else {
            st->overflow = true;                /* truncate; the line still fires on '\n' */
        }
    }
}
