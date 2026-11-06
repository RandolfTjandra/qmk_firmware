#include "mod_icons.h"

#define ICON 10 // icons are 10x10, upright view
#define GAP 3   // space between icons

// One uint16_t per row, bit 9 = leftmost pixel. Drawn upright (as you see them).
static const uint16_t ICON_CTRL[ICON] = { // ⌃
    0b0000000000,
    0b0000000000,
    0b0000110000,
    0b0001001000,
    0b0010000100,
    0b0100000010,
    0b1000000001,
    0b0000000000,
    0b0000000000,
    0b0000000000,
};
static const uint16_t ICON_ALT[ICON] = { // ⌥
    0b0000000000,
    0b1111001111,
    0b0001000000,
    0b0000100000,
    0b0000100000,
    0b0000010000,
    0b0000010000,
    0b0000001111,
    0b0000000000,
    0b0000000000,
};
static const uint16_t ICON_SHIFT[ICON] = { // ⇧
    0b0000110000,
    0b0001001000,
    0b0010000100,
    0b0100000010,
    0b1110000111,
    0b0010000100,
    0b0010000100,
    0b0010000100,
    0b0011111100,
    0b0000000000,
};
static const uint16_t ICON_GUI[ICON] = { // ⌘
    0b0110000110,
    0b1001001001,
    0b1001001001,
    0b0111111110,
    0b0001001000,
    0b0001001000,
    0b0111111110,
    0b1001001001,
    0b1001001001,
    0b0110000110,
};

// Upright (row r, col c) -> panel x = 127 - r, y = c (screen is mounted sideways).
static void set_px(uint8_t *buf, int r, int c) {
    if (r < 0 || r > 127 || c < 0 || c > 31) return;
    int x = 127 - r, y = c;
    buf[(y / 8) * 128 + x] |= (uint8_t)(1 << (y % 8));
}

static void draw_icon(uint8_t *buf, const uint16_t *icon, int top, int left) {
    for (int r = 0; r < ICON; r++) {
        for (int c = 0; c < ICON; c++) {
            if (icon[r] & (1 << (ICON - 1 - c))) set_px(buf, top + r, left + c);
        }
    }
}

void mod_icons_draw(uint8_t *buf, bool ctrl, bool alt, bool shift, bool gui) {
    const int t = MOD_ICONS_TOP, l = MOD_ICONS_LEFT, s = ICON + GAP;
    if (ctrl) draw_icon(buf, ICON_CTRL, t, l);
    if (alt) draw_icon(buf, ICON_ALT, t, l + s);
    if (shift) draw_icon(buf, ICON_SHIFT, t + s, l);
    if (gui) draw_icon(buf, ICON_GUI, t + s, l + s);
}
