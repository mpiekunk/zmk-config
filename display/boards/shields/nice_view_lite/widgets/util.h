/*
 * Drawing helpers for the nice!view lite widget, adapted from ZMK's nice_view
 * shield (MIT, The ZMK Contributors).
 *
 * The 160x68 panel is read in portrait on the Lily58, so the screen is three
 * 68x68 canvases, each drawn upright and rotated into place:
 *
 *   rows   0..67   top     (CANVAS_TOP)
 *   rows  68..135  middle  (CANVAS_MIDDLE)
 *   rows 136..159  bottom  (CANVAS_BOTTOM, only its first 24 rows are visible)
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

#define CANVAS_SIZE 68
#define CANVAS_BOTTOM_VISIBLE 24
#define CANVAS_COLOR_FORMAT LV_COLOR_FORMAT_L8 // smallest format lv_draw_sw_rotate supports
#define CANVAS_BUF_SIZE                                                                            \
    LV_CANVAS_BUF_SIZE(CANVAS_SIZE, CANVAS_SIZE, LV_COLOR_FORMAT_GET_BPP(CANVAS_COLOR_FORMAT),     \
                       LV_DRAW_BUF_STRIDE_ALIGN)

enum canvas_index { CANVAS_TOP, CANVAS_MIDDLE, CANVAS_BOTTOM, CANVAS_COUNT };

#define LVGL_BACKGROUND                                                                            \
    (IS_ENABLED(CONFIG_NICE_VIEW_LITE_WIDGET_INVERTED) ? lv_color_black() : lv_color_white())
#define LVGL_FOREGROUND                                                                            \
    (IS_ENABLED(CONFIG_NICE_VIEW_LITE_WIDGET_INVERTED) ? lv_color_white() : lv_color_black())

struct zmk_widget_status {
    sys_snode_t node;
    lv_obj_t *obj;
    uint8_t cbuf[CANVAS_COUNT][CANVAS_BUF_SIZE];
};

/* Creates the 160x68 container and its three canvases on `parent`. */
void widget_canvases_init(struct zmk_widget_status *widget, lv_obj_t *parent);

/* Returns the canvas cleared to the background color, ready to draw on. */
lv_obj_t *canvas_begin(struct zmk_widget_status *widget, enum canvas_index index);
/* Rotates the finished canvas into the panel's landscape orientation. */
void canvas_end(lv_obj_t *canvas);

void draw_text(lv_obj_t *canvas, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
               lv_text_align_t align, lv_color_t color, const char *txt);
void draw_rect(lv_obj_t *canvas, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t color);
void draw_hline(lv_obj_t *canvas, int32_t y);
/* Outlined bar whose fill is `percent` of its inner width. */
void draw_level_bar(lv_obj_t *canvas, int32_t y, int32_t h, uint8_t percent);
/* Battery percentage, or a bolt and the level while USB power is present. */
void format_battery(char *buf, size_t len, uint8_t level, bool charging);
