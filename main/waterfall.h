/*
 * A scrolling spectrogram ("waterfall") on an lv_canvas with a PSRAM RGB565 buffer. Each
 * push scrolls the image down one row and paints a new top row from an intensity array
 * (0..255 mapped through a blue→cyan→green→yellow→red gradient). There is no lv_chart in the
 * build; spectrum and 2.4 GHz-scan screens use this. LVGL calls only on the UI task.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lv_obj_t *canvas;
    uint16_t *buf;      /* RGB565, w*h, in PSRAM when available */
    int w, h;
} div_wf_t;

/* Create the canvas under `parent` at w*h. Returns false if the buffer could not be
 * allocated (the canvas is not created). */
bool div_wf_init(div_wf_t *wf, lv_obj_t *parent, int w, int h);
/* Scroll down one row and paint the top row from `n` intensities (0..255). */
void div_wf_push(div_wf_t *wf, const uint8_t *intens, int n);
/* Clear to the background colour. */
void div_wf_clear(div_wf_t *wf);
void div_wf_free(div_wf_t *wf);

#ifdef __cplusplus
}
#endif
