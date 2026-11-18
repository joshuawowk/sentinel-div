/* One-line text-input page that launches a parameterised companion command. See prompt.h. */
#include "prompt.h"
#include "ui_div.h"
#include "logview.h"
#include <stdio.h>
#include <string.h>

/* Modal: one prompt at a time. */
static char s_title[48];
static char s_prefix[72];
static char s_stop[40];
static lv_obj_t *s_ta;

static void on_kb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CANCEL) {
        div_page_back();        /* back to the submenu */
        return;
    }
    if (code != LV_EVENT_READY) {
        return;
    }
    const char *txt = s_ta ? lv_textarea_get_text(s_ta) : "";
    char cmd[200];
    if (txt && txt[0]) {
        snprintf(cmd, sizeof(cmd), "%s %s", s_prefix, txt);
    } else {
        snprintf(cmd, sizeof(cmd), "%s", s_prefix);     /* JanOS will show its usage error */
    }
    /* Open the live-output page on top of this prompt; Back returns here, then to the menu. */
    logview_open(s_title, cmd, s_stop[0] ? s_stop : "stop");
}

void prompt_open(const char *title, const char *label, const char *preset,
                 const char *cmd_prefix, const char *stop)
{
    strlcpy(s_title, title, sizeof(s_title));
    strlcpy(s_prefix, cmd_prefix, sizeof(s_prefix));
    strlcpy(s_stop, stop ? stop : "stop", sizeof(s_stop));

    div_page_t p;
    div_page_begin(&p, title, NULL);

    div_label(p.body, label, &lv_font_montserrat_20, C_TEXT);

    s_ta = lv_textarea_create(p.body);
    lv_textarea_set_one_line(s_ta, true);
    lv_textarea_set_max_length(s_ta, 96);
    lv_textarea_set_text(s_ta, preset ? preset : "");
    lv_obj_set_width(s_ta, LV_PCT(100));
    lv_obj_set_style_text_font(s_ta, &lv_font_montserrat_24, 0);

    lv_obj_t *kb = lv_keyboard_create(p.body);
    lv_obj_set_width(kb, LV_PCT(100));
    lv_obj_set_flex_grow(kb, 1);
    lv_keyboard_set_textarea(kb, s_ta);
    lv_obj_add_event_cb(kb, on_kb, LV_EVENT_ALL, NULL);
}
