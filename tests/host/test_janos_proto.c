/* Unit tests for the JanOS companion console parser (apps/div/main/janos_proto.c). */
#include "janos_proto.h"
#include "t.h"
#include <string.h>

/* --- line classification --- */
static void test_classify(void)
{
    janos_line_t l;

    janos_parse_line("[NRF_ESB] addr=A1B2C3D4E5 ch=42 rate=2M dev=mouse", &l);
    CHECK(l.kind == JANOS_LINE_TOKEN);
    CHECK(strcmp(l.token, "NRF_ESB") == 0);
    CHECK(strcmp(l.rest, "addr=A1B2C3D4E5 ch=42 rate=2M dev=mouse") == 0);

    janos_parse_line("[ZIG] END", &l);
    CHECK(l.kind == JANOS_LINE_TOKEN);
    CHECK(strcmp(l.token, "ZIG") == 0);
    CHECK(strcmp(l.rest, "END") == 0);

    /* token with no payload */
    janos_parse_line("[SUBGHZ_SPECTRUM_END]", &l);
    CHECK(l.kind == JANOS_LINE_TOKEN);
    CHECK(strcmp(l.token, "SUBGHZ_SPECTRUM_END") == 0);
    CHECK(strcmp(l.rest, "") == 0);

    /* human line */
    janos_parse_line("SUCCESS: Connected to 'AX4'", &l);
    CHECK(l.kind == JANOS_LINE_TEXT);
    CHECK(l.token[0] == '\0');
    CHECK(strcmp(l.rest, "SUCCESS: Connected to 'AX4'") == 0);

    /* a bracket with a space inside is not a token */
    janos_parse_line("[not a token] x", &l);
    CHECK(l.kind == JANOS_LINE_TEXT);

    /* an unterminated bracket is text */
    janos_parse_line("[oops no close", &l);
    CHECK(l.kind == JANOS_LINE_TEXT);

    /* empty brackets are text */
    janos_parse_line("[] hi", &l);
    CHECK(l.kind == JANOS_LINE_TEXT);

    /* empty string */
    janos_parse_line("", &l);
    CHECK(l.kind == JANOS_LINE_TEXT);
    CHECK(strcmp(l.rest, "") == 0);
}

/* --- key=val extraction --- */
static void test_kv(void)
{
    const char *r = "addr=A1B2C3D4E5 ch=42 rate=2M dev=mouse";
    char v[32];

    CHECK(janos_kv(r, "addr", v, sizeof(v)) && strcmp(v, "A1B2C3D4E5") == 0);
    CHECK(janos_kv(r, "ch", v, sizeof(v)) && strcmp(v, "42") == 0);
    CHECK(janos_kv(r, "rate", v, sizeof(v)) && strcmp(v, "2M") == 0);
    CHECK(janos_kv(r, "dev", v, sizeof(v)) && strcmp(v, "mouse") == 0);

    /* whole-key match only: "ch" must not match inside "much" */
    CHECK(!janos_kv("much=3 ch=9", "c", v, sizeof(v)));
    CHECK(janos_kv("much=3 ch=9", "ch", v, sizeof(v)) && strcmp(v, "9") == 0);
    CHECK(janos_kv("much=3 ch=9", "much", v, sizeof(v)) && strcmp(v, "3") == 0);

    /* absent key */
    CHECK(!janos_kv(r, "nope", v, sizeof(v)));
    CHECK(v[0] == '\0');

    /* empty value */
    CHECK(janos_kv("k= next=1", "k", v, sizeof(v)) && v[0] == '\0');

    /* truncation must not overflow */
    char small[4];
    CHECK(janos_kv("x=ABCDEFGH", "x", small, sizeof(small)));
    CHECK(strcmp(small, "ABC") == 0);

    /* int helper, incl. hex */
    CHECK(janos_kv_int(r, "ch", -1) == 42);
    CHECK(janos_kv_int("key=0xABC", "key", -1) == 0xABC);
    CHECK(janos_kv_int(r, "missing", 7) == 7);
    CHECK(janos_kv_int("rate=2M", "rate", -1) == 2);   /* strtol stops at 'M' */
}

/* --- error / busy markers --- */
static void test_markers(void)
{
    CHECK(janos_is_error_line("Command returned non-zero error code: 0x1 (ERROR)"));
    CHECK(!janos_is_error_line("[NRF24] detected"));
    CHECK(janos_is_busy_line("[WFACTL1] {\"v\":1,\"type\":\"error\",\"command\":\"console\",\"code\":\"busy\",\"reason\":\"radio_lease\"}"));
    CHECK(janos_is_busy_line("{\"code\": \"busy\"}"));
    CHECK(!janos_is_busy_line("[WFACTL1] {\"code\":\"ok\"}"));
}

/* --- line splitter: CRLF, ANSI, control, overflow --- */
static char g_lines[64][320];
static int g_n;
static void collect(const char *line, void *ctx)
{
    (void)ctx;
    if (g_n < 64) {
        strncpy(g_lines[g_n], line, sizeof(g_lines[0]) - 1);
        g_lines[g_n][sizeof(g_lines[0]) - 1] = '\0';
        g_n++;
    }
}

static void test_linebuf(void)
{
    janos_linebuf_t st;

    /* CRLF split, delivered without the CR */
    janos_linebuf_reset(&st);
    g_n = 0;
    const char *s1 = "line one\r\nline two\n";
    janos_linebuf_feed(&st, s1, strlen(s1), collect, NULL);
    CHECK(g_n == 2);
    CHECK(strcmp(g_lines[0], "line one") == 0);
    CHECK(strcmp(g_lines[1], "line two") == 0);

    /* chunk boundary in the middle of a line */
    janos_linebuf_reset(&st);
    g_n = 0;
    janos_linebuf_feed(&st, "[NRF_", 5, collect, NULL);
    janos_linebuf_feed(&st, "SCAN_TOP] ch=42\n", 16, collect, NULL);
    CHECK(g_n == 1);
    CHECK(strcmp(g_lines[0], "[NRF_SCAN_TOP] ch=42") == 0);

    /* ANSI CSI sequences (colour + cursor) stripped; echoed prompt kept as text */
    janos_linebuf_reset(&st);
    g_n = 0;
    const char *s3 = "\x1b[32mgreen\x1b[0m text\r\n\x1b[2K> \n";
    janos_linebuf_feed(&st, s3, strlen(s3), collect, NULL);
    CHECK(g_n == 2);
    CHECK(strcmp(g_lines[0], "green text") == 0);
    CHECK(strcmp(g_lines[1], "> ") == 0);

    /* a bare ESC-c (2-byte sequence, no '[') drops just the 'c' */
    janos_linebuf_reset(&st);
    g_n = 0;
    const char *s4 = "ab\x1b""cde\n";
    janos_linebuf_feed(&st, s4, strlen(s4), collect, NULL);
    CHECK(g_n == 1);
    CHECK(strcmp(g_lines[0], "abde") == 0);

    /* overflow: a very long line is truncated but still delivered once */
    janos_linebuf_reset(&st);
    g_n = 0;
    char big[600];
    memset(big, 'x', sizeof(big));
    big[sizeof(big) - 1] = '\n';
    janos_linebuf_feed(&st, big, sizeof(big), collect, NULL);
    CHECK(g_n == 1);
    CHECK(strlen(g_lines[0]) == 319);
}

int main(void)
{
    test_classify();
    test_kv();
    test_markers();
    test_linebuf();
    return DONE();
}
