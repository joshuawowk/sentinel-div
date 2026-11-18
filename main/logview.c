/* Live-output tool page. See logview.h and docs/div/design.md (concurrency idiom). */
#include "logview.h"
#include "ui_div.h"
#include "janos.h"
#include "janos_proto.h"
#include "reader.h"
#include <stdio.h>
#include <string.h>

#define RING      48
#define LV_LINE_MAX  192
#define MAX_ROWS  220
#define MAX_START 4

typedef struct {
    div_page_t page;
    div_reader_t reader;
    bool reader_up;
    lv_obj_t *log;
    lv_obj_t *last_row;
    lv_timer_t *timer;
    lv_obj_t *run_label;
    bool running;
    bool saw_busy;          /* a radio-lease "busy" refusal arrived (UI-thread only) */

    char start[MAX_START][64];
    int n_start;
    char stop_cmd[48];

    /* reader(producer) -> UI timer(consumer) line ring */
    portMUX_TYPE mux;
    char ring[RING][LV_LINE_MAX];
    volatile int head, tail;
    volatile unsigned dropped;
} logview_t;

static logview_t s;

/* ---- reader task: push each line into the ring (no LVGL here) ---- */
static void on_line(const char *line, void *ctx)
{
    (void)ctx;
    portENTER_CRITICAL(&s.mux);
    if (s.head - s.tail < RING) {
        strncpy(s.ring[s.head % RING], line, LV_LINE_MAX - 1);
        s.ring[s.head % RING][LV_LINE_MAX - 1] = '\0';
        s.head++;
    } else {
        s.dropped++;
    }
    portEXIT_CRITICAL(&s.mux);
}

static void append_row(const char *line)
{
    uint32_t color = C_TEXT;
    if (janos_is_error_line(line)) {
        color = C_BAD;
    } else if (janos_is_busy_line(line)) {
        color = C_WARN;
        s.saw_busy = true;      /* acted on in ui_tick (this runs on the UI task) */
    } else {
        janos_line_t cl;
        janos_parse_line(line, &cl);
        if (cl.kind == JANOS_LINE_TOKEN) {
            color = C_ACCENT;
        }
    }
    lv_obj_t *l = div_label(s.log, line[0] ? line : " ", &lv_font_montserrat_16, color);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    s.last_row = l;

    uint32_t rows = lv_obj_get_child_count(s.log);
    while (rows > MAX_ROWS) {
        lv_obj_delete(lv_obj_get_child(s.log, 0));
        rows--;
    }
}

/* ---- UI timer: drain the ring into the log ---- */
static void ui_tick(lv_timer_t *t)
{
    (void)t;
    for (;;) {
        char line[LV_LINE_MAX];
        portENTER_CRITICAL(&s.mux);
        if (s.head == s.tail) {
            portEXIT_CRITICAL(&s.mux);
            break;
        }
        strncpy(line, s.ring[s.tail % RING], LV_LINE_MAX);
        line[LV_LINE_MAX - 1] = '\0';
        s.tail++;
        portEXIT_CRITICAL(&s.mux);
        append_row(line);
    }
    if (s.last_row) {
        lv_obj_scroll_to_view(s.last_row, LV_ANIM_OFF);
    }
    if (s.saw_busy) {
        /* The companion refused on its radio lease. Surface it and mark the tool stopped so
         * the user can Re-run; never auto-retry in a loop, and never reboot (per protocol). */
        s.saw_busy = false;
        if (s.running) {
            s.running = false;
            if (s.run_label) {
                lv_label_set_text(s.run_label, LV_SYMBOL_PLAY "  Re-run");
            }
            div_status(&s.page, "companion busy — Re-run", C_WARN);
        }
    }
}

static void send_start(void)
{
    janos_flush_input();
    for (int i = 0; i < s.n_start; i++) {
        janos_sendf("%s", s.start[i]);
    }
    s.running = true;
}

static void send_stop(void)
{
    if (s.stop_cmd[0]) {
        janos_sendf("%s", s.stop_cmd);
    }
    s.running = false;
}

static void on_run_toggle(lv_event_t *e)
{
    (void)e;
    if (s.running) {
        send_stop();
        if (s.run_label) {
            lv_label_set_text(s.run_label, LV_SYMBOL_PLAY "  Re-run");
        }
        div_status(&s.page, "stopped", C_MUTED);
    } else {
        send_start();
        if (s.run_label) {
            lv_label_set_text(s.run_label, LV_SYMBOL_STOP "  Stop");
        }
        div_status(&s.page, "running", C_GOOD);
    }
}

static void on_close(void)
{
    if (s.timer) {
        lv_timer_delete(s.timer);
        s.timer = NULL;
    }
    send_stop();
    if (s.reader_up) {
        div_reader_stop(&s.reader);
        s.reader_up = false;
    }
    s.last_row = NULL;
    s.log = NULL;
    s.run_label = NULL;
}

void logview_open_seq(const char *title, const char *const *start_cmds, int n, const char *stop_cmd)
{
    memset(&s, 0, sizeof(s));
    s.mux = (portMUX_TYPE)portMUX_INITIALIZER_UNLOCKED;
    s.n_start = n > MAX_START ? MAX_START : n;
    for (int i = 0; i < s.n_start; i++) {
        strncpy(s.start[i], start_cmds[i], sizeof(s.start[0]) - 1);
    }
    if (stop_cmd) {
        strncpy(s.stop_cmd, stop_cmd, sizeof(s.stop_cmd) - 1);
    }

    div_page_begin(&s.page, title, on_close);

    /* control row */
    lv_obj_t *ctrl = lv_obj_create(s.page.body);
    lv_obj_remove_style_all(ctrl);
    lv_obj_set_size(ctrl, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(ctrl, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ctrl, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ctrl, 12, 0);
    lv_obj_t *run = div_button(ctrl, LV_SYMBOL_STOP "  Stop", on_run_toggle, NULL);
    s.run_label = lv_obj_get_child(run, 0);

    /* scrolling log */
    s.log = lv_obj_create(s.page.body);
    lv_obj_set_width(s.log, LV_PCT(100));
    lv_obj_set_flex_grow(s.log, 1);
    lv_obj_set_style_bg_color(s.log, lv_color_hex(C_CARD), 0);
    lv_obj_set_style_bg_opa(s.log, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s.log, lv_color_hex(C_LINE), 0);
    lv_obj_set_style_border_width(s.log, 1, 0);
    lv_obj_set_style_radius(s.log, 8, 0);
    lv_obj_set_style_pad_all(s.log, 12, 0);
    lv_obj_set_style_pad_row(s.log, 2, 0);
    lv_obj_set_flex_flow(s.log, LV_FLEX_FLOW_COLUMN);

    if (!janos_ready()) {
        append_row("Companion link not started.");
    } else if (!janos_present()) {
        append_row("Waiting for the companion board (attach the C5 to the Grove UART)...");
    }

    s.reader_up = true;
    div_reader_start(&s.reader, "div-log", on_line, NULL);
    s.timer = lv_timer_create(ui_tick, 120, NULL);
    send_start();
    div_status(&s.page, "running", C_GOOD);
}

void logview_open(const char *title, const char *start_cmd, const char *stop_cmd)
{
    const char *one[1] = { start_cmd };
    logview_open_seq(title, one, 1, stop_cmd);
}
