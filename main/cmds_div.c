/* DIV console commands. See cmds_div.h. */
#include "cmds_div.h"
#include "janos.h"
#include "janos_proto.h"
#include "sapp_console.h"
#include <string.h>
#include <stdio.h>

typedef struct {
    int count;
} drain_ctx_t;

static void drain_line(const char *line, void *ctx)
{
    drain_ctx_t *d = ctx;
    if (line[0]) {
        console_line("%s", line);
        d->count++;
    }
}

static void cmd_comp(int argc, char **argv)
{
    if (!janos_ready()) {
        console_err("companion link not started");
        return;
    }
    if (argc < 2) {
        console_err("usage: comp <command words...>");
        return;
    }
    /* Claim the RX stream so neither a screen reader nor the presence heartbeat steals the
     * reply bytes. Refuses at once if a screen tool owns it; waits out a brief heartbeat. */
    if (!janos_rx_claim(1000)) {
        console_err("a screen tool is using the companion; close it first");
        return;
    }
    char line[224];
    size_t pos = 0;
    for (int i = 1; i < argc; i++) {
        int n = snprintf(line + pos, sizeof(line) - pos, "%s%s", i > 1 ? " " : "", argv[i]);
        if (n < 0 || (size_t)n >= sizeof(line) - pos) {
            break;
        }
        pos += (size_t)n;
    }

    janos_flush_input();
    janos_sendf("%s", line);

    /* Drain reply lines for ~1.5 s while we hold the stream. */
    janos_linebuf_t lb;
    janos_linebuf_reset(&lb);
    drain_ctx_t d = {0};
    char buf[256];
    for (int i = 0; i < 15; i++) {
        int got = janos_read(buf, sizeof(buf), 100);
        if (got > 0) {
            janos_linebuf_feed(&lb, buf, (size_t)got, drain_line, &d);
        }
    }
    janos_rx_unclaim();
    console_ok("%d line(s)", d.count);
}

static void cmd_complink(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    console_line("link: %s", janos_link_desc());
    console_line("present: %s (last rx %lu ms ago)",
                 janos_present() ? "yes" : "no", (unsigned long)janos_since_rx_ms());
    console_ok("ok");
}

void div_register_cmds(void)
{
    console_register("comp", "send a line to the companion and print its reply", cmd_comp);
    console_register("complink", "show the companion UART link and presence", cmd_complink);
}
