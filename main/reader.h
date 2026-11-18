/*
 * A per-screen companion reader task. It reads RX bytes from the JanOS link, splits them into
 * lines (janos_proto), and calls on_line() for each. on_line runs ON THE READER TASK, not the
 * UI task: a screen must copy what it needs into shared state under a portMUX and set a dirty
 * flag, then repaint from an lv_timer on the UI task. See docs/div/design.md.
 *
 * A screen starts one in its open() and stops it (which poll-joins the task) in its cleanup().
 */
#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "janos_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*div_on_line_t)(const char *line, void *ctx);

typedef struct {
    TaskHandle_t task;
    volatile bool alive;
    div_on_line_t on_line;
    void *ctx;
    janos_linebuf_t lb;
} div_reader_t;

/* Start the reader task. `name` is the FreeRTOS task name (<=15 chars used). */
void div_reader_start(div_reader_t *r, const char *name, div_on_line_t on_line, void *ctx);
/* Stop it: clears alive and poll-joins the task (bounded wait). Safe if never started. */
void div_reader_stop(div_reader_t *r);

#ifdef __cplusplus
}
#endif
