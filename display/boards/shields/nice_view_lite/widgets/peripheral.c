/*
 * Peripheral (right half) screen: link to the left half and this half's
 * battery, both in the top canvas; the rest stays blank. It changes only when
 * the link drops or reconnects and when the battery level moves.
 *
 * Adapted from ZMK's nice_view peripheral widget (MIT, The ZMK Contributors).
 */

#include <stdio.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/usb.h>

#include "status.h"

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

static struct {
    uint8_t battery;
    bool charging;
    bool connected;
} state;

static void draw_top(struct zmk_widget_status *widget) {
    lv_obj_t *canvas = canvas_begin(widget, CANVAS_TOP);
    char text[16];

    draw_text(canvas, 0, 0, CANVAS_SIZE, &lv_font_montserrat_16, LV_TEXT_ALIGN_LEFT,
              LVGL_FOREGROUND,
              state.connected ? LV_SYMBOL_WIFI " link" : LV_SYMBOL_CLOSE " link");
    if (state.charging) {
        draw_text(canvas, 0, 0, CANVAS_SIZE, &lv_font_montserrat_16, LV_TEXT_ALIGN_RIGHT,
                  LVGL_FOREGROUND, LV_SYMBOL_CHARGE);
    }
    draw_hline(canvas, 22);

    snprintf(text, sizeof(text), "%u%%", state.battery);
    draw_text(canvas, 0, 28, CANVAS_SIZE, &lv_font_montserrat_26, LV_TEXT_ALIGN_CENTER,
              LVGL_FOREGROUND, text);
    draw_level_bar(canvas, 60, 7, state.battery);

    canvas_end(canvas);
}

#define FOR_EACH_WIDGET(fn)                                                                        \
    do {                                                                                           \
        struct zmk_widget_status *widget;                                                          \
        SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { fn(widget); }                       \
    } while (0)

struct battery_state {
    uint8_t level;
    bool charging;
};

static void battery_update_cb(struct battery_state s) {
    state.battery = s.level;
    state.charging = s.charging;
    FOR_EACH_WIDGET(draw_top);
}

static struct battery_state battery_get_state(const zmk_event_t *eh) {
    return (struct battery_state){
        .level = zmk_battery_state_of_charge(),
        .charging = IS_ENABLED(CONFIG_USB_DEVICE_STACK) && zmk_usb_is_powered(),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery, struct battery_state, battery_update_cb,
                            battery_get_state)
ZMK_SUBSCRIPTION(widget_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_battery, zmk_usb_conn_state_changed);
#endif

struct link_state {
    bool connected;
};

static void link_update_cb(struct link_state s) {
    state.connected = s.connected;
    FOR_EACH_WIDGET(draw_top);
}

static struct link_state link_get_state(const zmk_event_t *eh) {
    return (struct link_state){.connected = zmk_split_bt_peripheral_is_connected()};
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_link, struct link_state, link_update_cb, link_get_state)
ZMK_SUBSCRIPTION(widget_link, zmk_split_peripheral_status_changed);

int zmk_widget_status_init(struct zmk_widget_status *widget, lv_obj_t *parent) {
    widget_canvases_init(widget, parent);
    sys_slist_append(&widgets, &widget->node);

    widget_battery_init();
    widget_link_init();

    return 0;
}

lv_obj_t *zmk_widget_status_obj(struct zmk_widget_status *widget) { return widget->obj; }
