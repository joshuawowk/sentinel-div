/*
 * The DIV on-screen UI: a home grid of categories, a page stack, and the shared widgets and
 * palette every screen uses. Reproduces ESP32-DIV's two-level menu on the Tab5's LVGL panel.
 *
 * Threading: everything here touches LVGL and must run on the UI task or under gfx_lock().
 * Companion reply lines arrive on a reader task (reader.h); a screen marshals them to the UI
 * with a portMUX + dirty flag and an lv_timer, never by calling LVGL from the reader.
 */
#pragma once
#include <stdbool.h>
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* GitHub-dark palette, shared with the repo's other apps. */
#define C_BG     0x0d1117
#define C_CARD   0x161b22
#define C_CARD2  0x1c2230
#define C_LINE   0x30363d
#define C_TEXT   0xe6edf3
#define C_MUTED  0x8b949e
#define C_ACCENT 0x2f81f7
#define C_GOOD   0x3fb950
#define C_WARN   0xd29922
#define C_BAD    0xf85149

/* Build the home grid and start the key poller. Call under gfx_lock() after gfx_init(). */
void ui_div_start(void);

/* ---- page stack ----
 * A page is a full-screen container on lv_layer_top. Opening pushes; Back (button or the
 * keyboard Esc) pops, running the page's on_close first. The home grid is the bottom page and
 * never pops (its Back/Esc is a no-op; it has its own "Return to launcher"). */

typedef struct {
    lv_obj_t *root;     /* the full-screen page container */
    lv_obj_t *header;   /* top row: Back + title + status */
    lv_obj_t *title;    /* title label */
    lv_obj_t *status;   /* right-aligned status label (set with div_status) */
    lv_obj_t *body;     /* flex-column content area the screen fills */
} div_page_t;

/*
 * Begin a new page titled `title`, push it on the stack and fill *p. `on_close` runs just
 * before the page is deleted (stop companion ops, join reader tasks); NULL if nothing to do.
 */
void div_page_begin(div_page_t *p, const char *title, void (*on_close)(void));
/* Pop the top page (unless it is the home grid). Safe to call from an LVGL event. */
void div_page_back(void);
/* Pop every page back to the home grid (e.g. before returning to the launcher). */
void div_page_home(void);
/* Set the right-aligned status text/colour on a page. */
void div_status(div_page_t *p, const char *text, uint32_t color);

/* ---- submenu helper ----
 * A category screen is a submenu: a scrollable column of tool tiles. */
typedef struct {
    const char *name;           /* tile label */
    const char *icon;           /* an LV_SYMBOL_* (may be NULL) */
    const char *note;           /* subtitle under the name */
    void (*on_select)(void);    /* custom opener; if NULL and cmd set, opens a logview */
    const char *cmd;            /* companion start command for the default logview opener */
    const char *stop;           /* stop command for that logview (default "stop" if NULL) */
    bool unavailable;           /* greyed; on tap shows unavail_msg (or note) */
    const char *unavail_msg;    /* why it is unavailable */
} div_item_t;

/* Open a titled submenu page listing `n` items. */
void div_submenu_open(const char *title, const div_item_t *items, int n);

/* ---- widget helpers ---- */
lv_obj_t *div_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color);
/* A card-styled button with a label; cb on LV_EVENT_CLICKED, user_data passed through. */
lv_obj_t *div_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user_data);
/* A full-width list row button (for scrollable lists). */
lv_obj_t *div_row(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user_data);

#ifdef __cplusplus
}
#endif
