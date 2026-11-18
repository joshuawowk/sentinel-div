/* Per-screen companion reader task. See reader.h. */
#include "reader.h"
#include "janos.h"
#include <string.h>

#define RX_CHUNK 512

static void line_trampoline(const char *line, void *ctx)
{
    div_reader_t *r = ctx;
    janos_note_rx();
    if (r->on_line) {
        r->on_line(line, r->ctx);
    }
}

static void reader_task(void *arg)
{
    div_reader_t *r = arg;
    char buf[RX_CHUNK];
    while (r->alive) {
        int n = janos_read(buf, sizeof(buf), 100);
        if (n > 0) {
            janos_linebuf_feed(&r->lb, buf, (size_t)n, line_trampoline, r);
        } else {
            /* No bytes (timeout) or the link is not installed: back off so a missing or
             * torn-down companion UART can never turn this into a busy-spin. */
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
    r->task = NULL;     /* publish before deleting; div_reader_stop polls this */
    vTaskDelete(NULL);
}

void div_reader_start(div_reader_t *r, const char *name, div_on_line_t on_line, void *ctx)
{
    memset(r, 0, sizeof(*r));
    janos_linebuf_reset(&r->lb);
    r->on_line = on_line;
    r->ctx = ctx;
    r->alive = true;
    janos_rx_acquire();     /* claim the RX stream so console `comp` won't steal bytes */
    if (xTaskCreate(reader_task, name, 4096, r, 5, &r->task) != pdPASS) {
        janos_rx_release();
        r->task = NULL;
        r->alive = false;
    }
}

void div_reader_stop(div_reader_t *r)
{
    if (!r->alive && !r->task) {
        return;
    }
    r->alive = false;
    for (int i = 0; i < 50 && r->task; i++) {   /* up to ~1 s */
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    janos_rx_release();
}
