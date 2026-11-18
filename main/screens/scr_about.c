/*
 * About: the app, the build, the companion link, and a button to query the companion's
 * firmware version. See docs/div/design.md.
 */
#include "ui_div.h"
#include "screens.h"
#include "logview.h"
#include "janos.h"
#include "esp_app_desc.h"
#include <stdio.h>

static void on_companion_version(lv_event_t *e)
{
    (void)e;
    logview_open("Companion version", "version", "");
}

void scr_about_page(void)
{
    div_page_t p;
    div_page_begin(&p, "About", NULL);

    lv_obj_t *card = lv_obj_create(p.body);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_style_bg_color(card, lv_color_hex(C_CARD), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(C_LINE), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 8, 0);
    lv_obj_set_style_pad_all(card, 24, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 10, 0);

    div_label(card, "Sentinel DIV", &lv_font_montserrat_32, C_TEXT);
    div_label(card,
              "ESP32-DIV wireless multitool, ported to the M5Stack Tab5 under Sentinel.\n"
              "Radios run on a JanOS ESP32-C5 companion over a UART console link.",
              &lv_font_montserrat_16, C_MUTED);

    const esp_app_desc_t *d = esp_app_get_description();
    char buf[128];
    snprintf(buf, sizeof(buf), "App version: %s", d->version);
    div_label(card, buf, &lv_font_montserrat_20, C_TEXT);
    snprintf(buf, sizeof(buf), "Built: %s %s (IDF %s)", d->date, d->time, d->idf_ver);
    div_label(card, buf, &lv_font_montserrat_16, C_MUTED);

    snprintf(buf, sizeof(buf), "Companion: %s — %s", janos_link_desc(),
             janos_present() ? "linked" : "not detected");
    div_label(card, buf, &lv_font_montserrat_20, janos_present() ? C_GOOD : C_WARN);

    div_button(card, LV_SYMBOL_REFRESH "  Query companion version", on_companion_version, NULL);

    div_label(card,
              "Dual-use security-research tool. Use only on networks, devices and spectrum "
              "you own or are authorized to test.",
              &lv_font_montserrat_16, C_MUTED);
}
