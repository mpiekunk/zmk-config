/*
 * Adapted from ZMK's nice_view shield (MIT, The ZMK Contributors).
 */

#include <stdio.h>
#include <string.h>

#include "util.h"

/* Canvas x offsets inside the 160 px wide container: top, middle, bottom. */
static const int32_t canvas_x[CANVAS_COUNT] = {160 - CANVAS_SIZE, 160 - 2 * CANVAS_SIZE,
                                               160 - 3 * CANVAS_SIZE};

void widget_canvases_init(struct zmk_widget_status *widget, lv_obj_t *parent) {
    widget->obj = lv_obj_create(parent);
    lv_obj_set_size(widget->obj, 160, 68);

    for (int i = 0; i < CANVAS_COUNT; i++) {
        lv_obj_t *canvas = lv_canvas_create(widget->obj);
        lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, canvas_x[i], 0);
        lv_canvas_set_buffer(canvas, widget->cbuf[i], CANVAS_SIZE, CANVAS_SIZE,
                             CANVAS_COLOR_FORMAT);
        lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    }
}

lv_obj_t *canvas_begin(struct zmk_widget_status *widget, enum canvas_index index) {
    lv_obj_t *canvas = lv_obj_get_child(widget->obj, index);
    lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    return canvas;
}

void canvas_end(lv_obj_t *canvas) {
    static uint8_t buf_copy[CANVAS_BUF_SIZE];
    uint8_t *buf = lv_canvas_get_draw_buf(canvas)->data;
    memcpy(buf_copy, buf, sizeof(buf_copy));

    const uint32_t stride = lv_draw_buf_width_to_stride(CANVAS_SIZE, CANVAS_COLOR_FORMAT);
    lv_draw_sw_rotate(buf_copy, buf, CANVAS_SIZE, CANVAS_SIZE, stride, stride,
                      LV_DISPLAY_ROTATION_270, CANVAS_COLOR_FORMAT);
    lv_obj_invalidate(canvas);
}

void draw_text(lv_obj_t *canvas, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
               lv_text_align_t align, lv_color_t color, const char *txt) {
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.color = color;
    dsc.font = font;
    dsc.align = align;
    dsc.text = txt;

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_area_t coords = {x, y, x + w - 1, y + CANVAS_SIZE};
    lv_draw_label(&layer, &dsc, &coords);
    lv_canvas_finish_layer(canvas, &layer);
}

void draw_rect(lv_obj_t *canvas, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;

    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    lv_area_t coords = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(&layer, &dsc, &coords);
    lv_canvas_finish_layer(canvas, &layer);
}

void draw_hline(lv_obj_t *canvas, int32_t y) {
    draw_rect(canvas, 0, y, CANVAS_SIZE, 1, LVGL_FOREGROUND);
}

void draw_level_bar(lv_obj_t *canvas, int32_t y, int32_t h, uint8_t percent) {
    const int32_t inner = CANVAS_SIZE - 4;

    draw_rect(canvas, 0, y, CANVAS_SIZE, h, LVGL_FOREGROUND);
    draw_rect(canvas, 1, y + 1, CANVAS_SIZE - 2, h - 2, LVGL_BACKGROUND);
    if (percent > 0) {
        draw_rect(canvas, 2, y + 2, MAX(1, MIN(percent, 100) * inner / 100), h - 4,
                  LVGL_FOREGROUND);
    }
}

void format_battery(char *buf, size_t len, uint8_t level, bool charging) {
    /* The bolt takes the place of the % sign so "100" still fits beside "BT 5". */
    if (charging) {
        snprintf(buf, len, LV_SYMBOL_CHARGE "%u", level);
    } else {
        snprintf(buf, len, "%u%%", level);
    }
}
