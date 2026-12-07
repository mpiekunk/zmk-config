/*
 * Central (left half) screen, top to bottom:
 *
 *   output + battery %   USB, or BT symbol and profile number
 *   battery bar
 *   ⌃ ⌥ ⇧ ⌘              inverted while held, sticky or implied (Meh, Hyper)
 *   layer name           from the keymap's display-name
 *   WPM
 *
 * Every part is redrawn only when its value changes. Structure adapted from
 * ZMK's nice_view status widget (MIT, The ZMK Contributors).
 */

#include <stdio.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <dt-bindings/zmk/modifiers.h>
#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>
#include <zmk/wpm.h>

#include "status.h"

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

/* What is on screen; parts redraw from here when one value changes. */
static struct {
    uint8_t battery;
    bool charging;
    struct zmk_endpoint_instance endpoint;
    bool profile_connected;
    bool profile_bonded;
    zmk_mod_flags_t mods;
    zmk_keymap_layer_index_t layer_index;
    const char *layer_name;
    uint8_t wpm;
} state;

/* Top canvas layout (rows). */
#define BATTERY_BAR_Y 19
#define BATTERY_BAR_H 7
#define MODS_RULE_TOP_Y 30
#define MODS_Y 36
#define MODS_BOX_W 16
#define MODS_BOX_H 18
#define MODS_RULE_BOTTOM_Y 60

/*
 * 9x9 modifier glyphs, one row per entry, bit 8 is the leftmost pixel. In
 * macOS menu order: control, option, shift, command.
 */
#define GLYPH_SIZE 9
static const struct {
    zmk_mod_flags_t mask;
    uint16_t rows[GLYPH_SIZE];
} mod_glyphs[] = {
    {MOD_LCTL | MOD_RCTL, {0x000, 0x000, 0x010, 0x028, 0x044, 0x082, 0x101, 0x000, 0x000}},
    {MOD_LALT | MOD_RALT, {0x000, 0x000, 0x1CF, 0x020, 0x010, 0x008, 0x007, 0x000, 0x000}},
    {MOD_LSFT | MOD_RSFT, {0x010, 0x028, 0x044, 0x082, 0x1C7, 0x044, 0x044, 0x044, 0x07C}},
    {MOD_LGUI | MOD_RGUI, {0x0C6, 0x129, 0x129, 0x0FE, 0x028, 0x0FE, 0x129, 0x129, 0x0C6}},
};

static void draw_glyph(lv_obj_t *canvas, int32_t x, int32_t y, const uint16_t rows[],
                       lv_color_t color) {
    for (int r = 0; r < GLYPH_SIZE; r++) {
        for (int c = 0; c < GLYPH_SIZE; c++) {
            if (rows[r] & BIT(GLYPH_SIZE - 1 - c)) {
                lv_canvas_set_px(canvas, x + c, y + r, color, LV_OPA_COVER);
            }
        }
    }
}

static void output_text(char *buf, size_t len) {
    switch (state.endpoint.transport) {
    case ZMK_TRANSPORT_USB:
        snprintf(buf, len, LV_SYMBOL_USB);
        break;
    case ZMK_TRANSPORT_BLE: {
        const char *symbol = !state.profile_bonded       ? LV_SYMBOL_SETTINGS
                             : state.profile_connected ? LV_SYMBOL_WIFI
                                                       : LV_SYMBOL_CLOSE;
        /* No space: the widest case, "<bt>5" beside "100%", has to fit in 68 px. */
        snprintf(buf, len, "%s%d", symbol, state.endpoint.ble.profile_index + 1);
        break;
    }
    default:
        buf[0] = '\0';
    }
}

static void draw_top(struct zmk_widget_status *widget) {
    lv_obj_t *canvas = canvas_begin(widget, CANVAS_TOP);
    char text[16];

    output_text(text, sizeof(text));
    draw_text(canvas, 0, 0, CANVAS_SIZE, &lv_font_montserrat_16, LV_TEXT_ALIGN_LEFT,
              LVGL_FOREGROUND, text);

    format_battery(text, sizeof(text), state.battery, state.charging);
    draw_text(canvas, 0, 1, CANVAS_SIZE, &lv_font_montserrat_14, LV_TEXT_ALIGN_RIGHT,
              LVGL_FOREGROUND, text);
    draw_level_bar(canvas, BATTERY_BAR_Y, BATTERY_BAR_H, state.battery);

    draw_hline(canvas, MODS_RULE_TOP_Y);
    for (int i = 0; i < ARRAY_SIZE(mod_glyphs); i++) {
        const int32_t x = i * (MODS_BOX_W + 1);
        const bool active = state.mods & mod_glyphs[i].mask;

        draw_rect(canvas, x, MODS_Y, MODS_BOX_W, MODS_BOX_H, LVGL_FOREGROUND);
        if (!active) {
            draw_rect(canvas, x + 1, MODS_Y + 1, MODS_BOX_W - 2, MODS_BOX_H - 2, LVGL_BACKGROUND);
        }
        draw_glyph(canvas, x + (MODS_BOX_W - GLYPH_SIZE + 1) / 2,
                   MODS_Y + (MODS_BOX_H - GLYPH_SIZE) / 2, mod_glyphs[i].rows,
                   active ? LVGL_BACKGROUND : LVGL_FOREGROUND);
    }
    draw_hline(canvas, MODS_RULE_BOTTOM_Y);

    canvas_end(canvas);
}

static void draw_middle(struct zmk_widget_status *widget) {
    lv_obj_t *canvas = canvas_begin(widget, CANVAS_MIDDLE);
    char fallback[12];
    const char *name = state.layer_name;

    if (name == NULL || name[0] == '\0') {
        snprintf(fallback, sizeof(fallback), "L%d", state.layer_index);
        name = fallback;
    }
    draw_text(canvas, 0, 18, CANVAS_SIZE, &lv_font_montserrat_26, LV_TEXT_ALIGN_CENTER,
              LVGL_FOREGROUND, name);

    canvas_end(canvas);
}

static void draw_bottom(struct zmk_widget_status *widget) {
    lv_obj_t *canvas = canvas_begin(widget, CANVAS_BOTTOM);
    char text[12];

    draw_hline(canvas, 0);
    snprintf(text, sizeof(text), "%u wpm", state.wpm);
    draw_text(canvas, 0, 5, CANVAS_SIZE, &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER,
              LVGL_FOREGROUND, text);

    canvas_end(canvas);
}

#define FOR_EACH_WIDGET(fn)                                                                        \
    do {                                                                                           \
        struct zmk_widget_status *widget;                                                          \
        SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { fn(widget); }                       \
    } while (0)

/* Battery */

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
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);

    return (struct battery_state){
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
        .charging = IS_ENABLED(CONFIG_USB_DEVICE_STACK) && zmk_usb_is_powered(),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery, struct battery_state, battery_update_cb,
                            battery_get_state)
ZMK_SUBSCRIPTION(widget_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_battery, zmk_usb_conn_state_changed);
#endif

/* Output: USB or BLE profile */

struct output_state {
    struct zmk_endpoint_instance endpoint;
    bool connected;
    bool bonded;
};

static void output_update_cb(struct output_state s) {
    state.endpoint = s.endpoint;
    state.profile_connected = s.connected;
    state.profile_bonded = s.bonded;
    FOR_EACH_WIDGET(draw_top);
}

static struct output_state output_get_state(const zmk_event_t *eh) {
    return (struct output_state){
        .endpoint = zmk_endpoint_get_selected(),
#if IS_ENABLED(CONFIG_ZMK_BLE)
        .connected = zmk_ble_active_profile_is_connected(),
        .bonded = !zmk_ble_active_profile_is_open(),
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_output, struct output_state, output_update_cb,
                            output_get_state)
ZMK_SUBSCRIPTION(widget_output, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_output, zmk_usb_conn_state_changed);
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(widget_output, zmk_ble_active_profile_changed);
#endif

/*
 * Modifiers. Every key press raises this event, so the HID report is read on
 * the display thread, after the HID listener has applied the press, and the
 * screen is only redrawn when the modifiers actually changed. The report
 * includes implicit modifiers, so Meh and Hyper light up all of theirs.
 */

struct mods_state {
    uint8_t unused;
};

static void mods_update_cb(struct mods_state _s) {
    const zmk_mod_flags_t mods = zmk_hid_get_keyboard_report()->body.modifiers;

    if (mods != state.mods) {
        state.mods = mods;
        FOR_EACH_WIDGET(draw_top);
    }
}

static struct mods_state mods_get_state(const zmk_event_t *eh) { return (struct mods_state){0}; }

ZMK_DISPLAY_WIDGET_LISTENER(widget_mods, struct mods_state, mods_update_cb, mods_get_state)
ZMK_SUBSCRIPTION(widget_mods, zmk_keycode_state_changed);

/* Layer */

struct layer_state {
    zmk_keymap_layer_index_t index;
    const char *name;
};

static void layer_update_cb(struct layer_state s) {
    state.layer_index = s.index;
    state.layer_name = s.name;
    FOR_EACH_WIDGET(draw_middle);
}

static struct layer_state layer_get_state(const zmk_event_t *eh) {
    const zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();

    return (struct layer_state){
        .index = index,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index)),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer, struct layer_state, layer_update_cb, layer_get_state)
ZMK_SUBSCRIPTION(widget_layer, zmk_layer_state_changed);

/* WPM: ZMK only raises this when the value changes, at most once a second. */

struct wpm_state {
    uint8_t wpm;
};

static void wpm_update_cb(struct wpm_state s) {
    state.wpm = s.wpm;
    FOR_EACH_WIDGET(draw_bottom);
}

static struct wpm_state wpm_get_state(const zmk_event_t *eh) {
    return (struct wpm_state){.wpm = zmk_wpm_get_state()};
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_wpm, struct wpm_state, wpm_update_cb, wpm_get_state)
ZMK_SUBSCRIPTION(widget_wpm, zmk_wpm_state_changed);

int zmk_widget_status_init(struct zmk_widget_status *widget, lv_obj_t *parent) {
    widget_canvases_init(widget, parent);
    sys_slist_append(&widgets, &widget->node);

    widget_battery_init();
    widget_output_init();
    widget_mods_init();
    widget_layer_init();
    widget_wpm_init();

    return 0;
}

lv_obj_t *zmk_widget_status_obj(struct zmk_widget_status *widget) { return widget->obj; }
