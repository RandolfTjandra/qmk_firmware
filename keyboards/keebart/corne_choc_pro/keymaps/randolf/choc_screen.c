// The Corne Choc Pro's screens: 64x128, upright. The shared pictures are 32x128 and go in the middle;
// screens of its own (choc_screens.h) use all of it.
#include QMK_KEYBOARD_H
#include <stdio.h>
#include "choc_screens.h"

#define LEFT_EDGE ((WIDE - 32) / 2)

// Each screen's power has its own switch.
static pin_t power_pin(void) {
    return is_keyboard_left() ? GP5 : GP25;
}

void keyboard_post_init_kb(void) {
    gpio_set_pin_output(power_pin());
    gpio_write_pin_low(power_pin());
    wait_ms(5);
    keyboard_post_init_user();
    if (!is_keyboard_master()) wait_ms(90); // let the other half get ready
}

oled_rotation_t oled_init_user(oled_rotation_t rotation) {
    return OLED_ROTATION_90;
}

bool oled_task_kb(void) {
    static bool powered = false;
    if (!powered) {
        gpio_write_pin_high(power_pin());
        wait_ms(20);
        oled_clear();
        powered = true;
    }
    return oled_task_user();
}

// buf is a Unicorne picture, lying on its side: 4 rows of 128 bytes, 8 dots to a byte.
// Upright (r, c) is at (127 - r, c) on its left screen and (r, 31 - c) on its right one.
void screen_send(const uint8_t *buf, bool left) {
    static uint8_t up[WIDE_BUF_SIZE];
    memset(up, 0, sizeof(up));
    for (int r = 0; r < 128; r++) {
        for (int c = 0; c < 32; c++) {
            int x = left ? 127 - r : r, y = left ? c : 31 - c;
            if (buf[y / 8 * 128 + x] >> (y % 8) & 1) up[r / 8 * WIDE + LEFT_EDGE + c] |= 1 << (r % 8);
        }
    }
    oled_write_raw((const char *)up, sizeof(up)); // only changed bytes get sent
}

// The last key's name, from the keymap as it is on the layer that's on.
void own_key_name(uint8_t key, char *out, int size) {
    bool     right = key >> 7;
    keypos_t at    = {.row = (key >> 3 & 3) + (right ? MATRIX_ROWS / 2 : 0), .col = right ? 5 - (key & 7) : key & 7};
    uint16_t k     = KC_NO;
    for (int layer = get_highest_layer(layer_state); layer >= 0; layer--) {
        if (layer && !(layer_state >> layer & 1)) continue;
        if ((k = keymap_key_to_keycode(layer, at)) != KC_TRNS) break;
    }
    if (IS_QK_MOD_TAP(k)) k = QK_MOD_TAP_GET_TAP_KEYCODE(k);
    if (IS_QK_LAYER_TAP(k)) k = QK_LAYER_TAP_GET_TAP_KEYCODE(k);
    static const struct {
        uint16_t    k;
        const char *name;
    } names[] = {{KC_SPC, "Space"}, {KC_ENT, "Enter"}, {KC_BSPC, "Bksp"}, {KC_TAB, "Tab"}, {KC_ESC, "Esc"}, {QK_GESC, "Esc"}, {KC_DEL, "Del"}, {KC_LSFT, "Shift"}, {KC_LGUI, "Cmd"},
                 {KC_LEFT, "Left"}, {KC_RIGHT, "Right"}, {KC_UP, "Up"}, {KC_DOWN, "Down"}, {KC_COMM, ","}, {KC_DOT, "."}, {KC_SLSH, "/"}, {KC_SCLN, ";"}, {KC_QUOT, "'"}, {KC_MINS, "-"},
                 {KC_EQL, "="}, {KC_LBRC, "["}, {KC_RBRC, "]"}, {KC_BSLS, "\\"}, {KC_GRV, "`"}};
    out[0] = out[1] = 0; // no name: nothing
    if (k >= KC_A && k <= KC_Z) out[0] = 'A' + (k - KC_A);
    if (k >= KC_1 && k <= KC_0) out[0] = k == KC_0 ? '0' : '1' + (k - KC_1);
    if (k >= KC_F1 && k <= KC_F12) snprintf(out, size, "F%d", k - KC_F1 + 1);
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (names[i].k == k) snprintf(out, size, "%s", names[i].name);
}

static uint8_t own[WIDE_BUF_SIZE];

// A screen of this keyboard's own. raw gets the middle of it, for dissolving from one screen to the next.
bool screen_own(uint8_t screen, const idle_in_t *in, uint8_t *raw) {
    static uint8_t drawn = IDLE_COUNT;
    if (in->rest && screen == drawn) screen = IDLE_COUNT; // it stands still at rest, so the screen can go dark
    else drawn = screen;
    own_render(screen, in, own);
    if (drawn < IDLE_SCREENS) return false;
    memset(raw, 0, IDLE_BUF_SIZE);
    for (int r = 0; r < 128; r++)
        for (int c = 0; c < 32; c++)
            if (own[r / 8 * WIDE + LEFT_EDGE + c] >> (r % 8) & 1) raw[(31 - c) / 8 * 128 + r] |= 1 << ((31 - c) % 8);
    return true;
}

void screen_send_own(void) {
    oled_write_raw((const char *)own, sizeof(own));
}
