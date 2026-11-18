/* The DIV on-screen UI: home grid, page stack, shared widgets. See ui_div.h. */
#include "ui_div.h"
#include "screens.h"
#include "logview.h"
#include "janos.h"
#include "board.h"
#include "sapp.h"
#include <stdio.h>
#include <string.h>

#define MAX_DEPTH 6

typedef struct {
    lv_obj_t *root;
    void (*on_close)(void);
} page_entry_t;

static page_entry_t s_pages[MAX_DEPTH];
static int s_depth;
static lv_obj_t *s_home_status;

/* ---- widgets ---- */

lv_obj_t *div_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static void style_card(lv_obj_t *b)
{
    lv_obj_set_style_bg_color(b, lv_color_hex(C_CARD), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(C_LINE), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_CARD2), LV_STATE_PRESSED);
}

lv_obj_t *div_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *b = lv_button_create(parent);
    style_card(b);
    lv_obj_set_style_pad_hor(b, 18, 0);
    lv_obj_set_style_pad_ver(b, 12, 0);
    if (cb) {
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data);
    }
    lv_obj_t *l = div_label(b, text, &lv_font_montserrat_20, C_TEXT);
    lv_obj_center(l);
    return b;
}

lv_obj_t *div_row(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *b = lv_button_create(parent);
    style_card(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_style_pad_hor(b, 18, 0);
    lv_obj_set_style_pad_ver(b, 14, 0);
    if (cb) {
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data);
    }
    div_label(b, text, &lv_font_montserrat_20, C_TEXT);
    return b;
}

/* ---- page stack ---- */

static void on_back_btn(lv_event_t *e)
{
    (void)e;
    div_page_back();
}

void div_page_begin(div_page_t *p, const char *title, void (*on_close)(void))
{
    memset(p, 0, sizeof(*p));
    bool has_back = (s_depth > 0);      /* the home grid (depth 0) has no Back */

    p->root = lv_obj_create(lv_layer_top());
    lv_obj_set_size(p->root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(p->root, lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_opa(p->root, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(p->root, 0, 0);
    lv_obj_set_style_radius(p->root, 0, 0);
    lv_obj_set_style_pad_all(p->root, 20, 0);
    lv_obj_set_style_pad_row(p->root, 14, 0);
    lv_obj_set_flex_flow(p->root, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(p->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(p->root, LV_OBJ_FLAG_CLICKABLE);    /* swallow taps meant for lower pages */

    p->header = lv_obj_create(p->root);
    lv_obj_remove_style_all(p->header);
    lv_obj_set_size(p->header, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(p->header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p->header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p->header, 12, 0);

    if (has_back) {
        div_button(p->header, LV_SYMBOL_LEFT "  Back", on_back_btn, NULL);
    }
    p->title = div_label(p->header, title, &lv_font_montserrat_32, C_TEXT);
    lv_obj_t *sp = lv_obj_create(p->header);
    lv_obj_remove_style_all(sp);
    lv_obj_set_flex_grow(sp, 1);
    lv_obj_set_height(sp, 1);
    p->status = div_label(p->header, "", &lv_font_montserrat_20, C_MUTED);

    p->body = lv_obj_create(p->root);
    lv_obj_set_width(p->body, LV_PCT(100));
    lv_obj_set_flex_grow(p->body, 1);
    lv_obj_set_style_bg_opa(p->body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(p->body, 0, 0);
    lv_obj_set_style_pad_all(p->body, 0, 0);
    lv_obj_set_style_pad_row(p->body, 10, 0);
    lv_obj_set_flex_flow(p->body, LV_FLEX_FLOW_COLUMN);

    if (s_depth < MAX_DEPTH) {
        s_pages[s_depth].root = p->root;
        s_pages[s_depth].on_close = on_close;
        s_depth++;
    }
}

void div_page_back(void)
{
    if (s_depth <= 1) {
        return;         /* never pop the home grid */
    }
    page_entry_t *top = &s_pages[s_depth - 1];
    if (top->on_close) {
        top->on_close();
    }
    lv_obj_delete(top->root);
    top->root = NULL;
    top->on_close = NULL;
    s_depth--;
}

void div_page_home(void)
{
    while (s_depth > 1) {
        div_page_back();
    }
}

void div_status(div_page_t *p, const char *text, uint32_t color)
{
    if (p && p->status) {
        lv_label_set_text(p->status, text);
        lv_obj_set_style_text_color(p->status, lv_color_hex(color), 0);
    }
}

/* ---- submenu ---- */

static void submenu_item_cb(lv_event_t *e)
{
    const div_item_t *it = lv_event_get_user_data(e);
    if (!it) {
        return;
    }
    if (it->unavailable) {
        scr_placeholder(it->name, it->unavail_msg ? it->unavail_msg
                        : (it->note ? it->note : "Not available on the companion radio."));
        return;
    }
    if (it->on_select) {
        it->on_select();
    } else if (it->cmd) {
        logview_open(it->name, it->cmd, it->stop ? it->stop : "stop");
    }
}

void div_submenu_open(const char *title, const div_item_t *items, int n)
{
    div_page_t p;
    div_page_begin(&p, title, NULL);
    lv_obj_add_flag(p.body, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < n; i++) {
        const div_item_t *it = &items[i];
        lv_obj_t *b = lv_button_create(p.body);
        style_card(b);
        lv_obj_set_width(b, LV_PCT(100));
        lv_obj_set_style_pad_hor(b, 18, 0);
        lv_obj_set_style_pad_ver(b, 12, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_row(b, 2, 0);
        lv_obj_add_event_cb(b, submenu_item_cb, LV_EVENT_CLICKED, (void *)it);

        char head[80];
        snprintf(head, sizeof(head), "%s%s%s", it->icon ? it->icon : "", it->icon ? "  " : "",
                 it->name);
        div_label(b, head, &lv_font_montserrat_24, it->unavailable ? C_MUTED : C_TEXT);
        if (it->note) {
            div_label(b, it->note, &lv_font_montserrat_16, C_MUTED);
        }
    }
}

/* ---- placeholder (unavailable / unbuilt tool) ---- */

void scr_placeholder(const char *title, const char *message)
{
    div_page_t p;
    div_page_begin(&p, title, NULL);
    lv_obj_t *card = lv_obj_create(p.body);
    style_card(card);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, 24, 0);
    lv_obj_t *l = div_label(card, message, &lv_font_montserrat_24, C_MUTED);
    lv_obj_set_width(l, LV_PCT(90));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}

/* ---- home grid ---- */

static void open_wifi(lv_event_t *e)     { (void)e; scr_wifi_menu(); }
static void open_bt(lv_event_t *e)       { (void)e; scr_bluetooth_menu(); }
static void open_nrf(lv_event_t *e)      { (void)e; scr_nrf24_menu(); }
static void open_subghz(lv_event_t *e)   { (void)e; scr_subghz_menu(); }
static void open_tools(lv_event_t *e)    { (void)e; scr_tools_menu(); }
static void open_about(lv_event_t *e)    { (void)e; scr_about_page(); }

static void on_launcher(lv_event_t *e)
{
    (void)e;
    sapp_return_to_launcher();
}

static lv_obj_t *home_tile(lv_obj_t *parent, const char *icon, const char *name, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    style_card(b);
    lv_obj_set_size(b, 280, 150);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(b, 12, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    div_label(b, icon, &lv_font_montserrat_48, C_ACCENT);
    div_label(b, name, &lv_font_montserrat_24, C_TEXT);
    return b;
}

static void home_status_tick(lv_timer_t *t)
{
    (void)t;
    if (!s_home_status) {
        return;
    }
    char buf[96];
    if (janos_present()) {
        snprintf(buf, sizeof(buf), LV_SYMBOL_OK "  Companion linked  (%s)", janos_link_desc());
        lv_label_set_text(s_home_status, buf);
        lv_obj_set_style_text_color(s_home_status, lv_color_hex(C_GOOD), 0);
    } else {
        snprintf(buf, sizeof(buf), LV_SYMBOL_WARNING "  No companion  (%s) — attach the C5",
                 janos_link_desc());
        lv_label_set_text(s_home_status, buf);
        lv_obj_set_style_text_color(s_home_status, lv_color_hex(C_WARN), 0);
    }
}

/* ---- keyboard: Esc leaves the current screen (the standing rule) ---- */

static void keys_tick(lv_timer_t *t)
{
    (void)t;
    board_kbd_event_t ev;
    while (board_kbd_get(&ev)) {
        if (ev.keycode == 0x29) {       /* Esc */
            div_page_back();
        }
    }
}

void ui_div_start(void)
{
    div_page_t home;
    div_page_begin(&home, "ESP32-DIV", NULL);     /* depth 0: the home grid, no Back */

    lv_obj_t *grid = lv_obj_create(home.body);
    lv_obj_set_width(grid, LV_PCT(100));
    lv_obj_set_flex_grow(grid, 1);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_row(grid, 16, 0);
    lv_obj_set_style_pad_column(grid, 16, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);

    home_tile(grid, LV_SYMBOL_WIFI,      "Wi-Fi",    open_wifi);
    home_tile(grid, LV_SYMBOL_BLUETOOTH, "Bluetooth", open_bt);
    home_tile(grid, LV_SYMBOL_GPS,       "2.4 GHz",  open_nrf);
    home_tile(grid, LV_SYMBOL_SHUFFLE,   "Sub-GHz",  open_subghz);
    home_tile(grid, LV_SYMBOL_SETTINGS,  "Tools",    open_tools);
    home_tile(grid, LV_SYMBOL_LIST,      "About",    open_about);

    /* footer: companion status + return to launcher */
    lv_obj_t *footer = lv_obj_create(home.body);
    lv_obj_remove_style_all(footer);
    lv_obj_set_width(footer, LV_PCT(100));
    lv_obj_set_height(footer, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(footer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(footer, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(footer, 12, 0);
    s_home_status = div_label(footer, "", &lv_font_montserrat_16, C_MUTED);
    lv_obj_t *sp = lv_obj_create(footer);
    lv_obj_remove_style_all(sp);
    lv_obj_set_flex_grow(sp, 1);
    lv_obj_set_height(sp, 1);
    div_button(footer, LV_SYMBOL_HOME "  Return to Sentinel", on_launcher, NULL);

    lv_timer_create(home_status_tick, 1000, NULL);
    home_status_tick(NULL);
    lv_timer_create(keys_tick, 50, NULL);
}
