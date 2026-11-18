/* Scrolling RGB565 waterfall widget. See waterfall.h. */
#include "waterfall.h"
#include <string.h>
#include "esp_heap_caps.h"

#define WF_BG 0x0841      /* dark blue-ish background (RGB565) */

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* 0..255 intensity through a 5-stop gradient: blue -> cyan -> green -> yellow -> red. */
static uint16_t wf_color(uint8_t v)
{
    uint8_t r, g, b;
    if (v < 64) {               /* blue -> cyan */
        r = 0;
        g = (uint8_t)(v * 4);
        b = 255;
    } else if (v < 128) {       /* cyan -> green */
        r = 0;
        g = 255;
        b = (uint8_t)(255 - (v - 64) * 4);
    } else if (v < 192) {       /* green -> yellow */
        r = (uint8_t)((v - 128) * 4);
        g = 255;
        b = 0;
    } else {                    /* yellow -> red */
        r = 255;
        g = (uint8_t)(255 - (v - 192) * 4);
        b = 0;
    }
    return rgb565(r, g, b);
}

bool div_wf_init(div_wf_t *wf, lv_obj_t *parent, int w, int h)
{
    memset(wf, 0, sizeof(*wf));
    if (w <= 0 || h <= 0) {
        return false;
    }
    size_t px = (size_t)w * (size_t)h;
    wf->buf = heap_caps_malloc(px * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!wf->buf) {
        wf->buf = heap_caps_malloc(px * sizeof(uint16_t), MALLOC_CAP_8BIT);  /* internal fallback */
    }
    if (!wf->buf) {
        return false;
    }
    wf->w = w;
    wf->h = h;
    for (size_t i = 0; i < px; i++) {
        wf->buf[i] = WF_BG;
    }
    wf->canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(wf->canvas, wf->buf, w, h, LV_COLOR_FORMAT_RGB565);
    return true;
}

void div_wf_push(div_wf_t *wf, const uint8_t *intens, int n)
{
    if (!wf->buf || !wf->canvas) {
        return;
    }
    /* scroll every row down by one */
    for (int y = wf->h - 1; y > 0; y--) {
        memcpy(&wf->buf[y * wf->w], &wf->buf[(y - 1) * wf->w], (size_t)wf->w * sizeof(uint16_t));
    }
    /* paint the new top row */
    for (int x = 0; x < wf->w; x++) {
        uint8_t v = 0;
        if (n > 0 && intens) {
            int bin = (int)((long)x * n / wf->w);
            if (bin >= n) {
                bin = n - 1;
            }
            v = intens[bin];
        }
        wf->buf[x] = wf_color(v);
    }
    lv_obj_invalidate(wf->canvas);
}

void div_wf_clear(div_wf_t *wf)
{
    if (!wf->buf) {
        return;
    }
    size_t px = (size_t)wf->w * (size_t)wf->h;
    for (size_t i = 0; i < px; i++) {
        wf->buf[i] = WF_BG;
    }
    if (wf->canvas) {
        lv_obj_invalidate(wf->canvas);
    }
}

void div_wf_free(div_wf_t *wf)
{
    if (wf->canvas) {
        lv_obj_delete(wf->canvas);
        wf->canvas = NULL;
    }
    if (wf->buf) {
        heap_caps_free(wf->buf);
        wf->buf = NULL;
    }
}
