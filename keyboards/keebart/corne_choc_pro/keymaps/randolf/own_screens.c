// The screens only this keyboard has.
// Pure C (no QMK headers), so the screen picker can show it too.
#include <stdio.h>
#include <string.h>
#include "choc_screens.h"
#include "glcdfont.c"
#ifdef IDLE_ALL_SCREENS
#    define BUILT_IN(id) true
#else
#    include "idle_rotation.h"
#    define BUILT_IN(id) idle_screen_on[id]
#endif
#include "horizon/preset.c"

static uint32_t left_keys = 0, right_keys = 0; // pressed since start-up

// ---- the right screen of Keebart's older firmware (keymaps/vial_oled in github.com/Keebart/vial-qmk-keebart), redrawn here

static const uint8_t logo[72] = { // 24x24
    0x00, 0xf8, 0xfc, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0x7e, 0x3e, 0x1e, 0x8e, 0x8e, 0x9e, 0x3e, 0x7e,
    0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfc, 0xf8, 0x00, 0x00, 0xff, 0xff, 0xff, 0xcf, 0xcf, 0x99, 0x38,
    0x70, 0xe6, 0xce, 0x9c, 0x39, 0x73, 0x67, 0x0e, 0x1c, 0x99, 0xf3, 0xf3, 0xff, 0xff, 0xff, 0x00,
    0x00, 0x1f, 0x3f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7e, 0x7c, 0x79, 0x71, 0x71, 0x78, 0x7c, 0x7e,
    0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x3f, 0x1f, 0x00
};

static void text(uint8_t *up, int col, int row, const char *s) {
    for (; *s; s++, col++) memcpy(up + row * WIDE + col * 6, font + (uint8_t)*s * 6, 6);
}

static void right(uint8_t *up, int row, const char *s) { // against the right edge: 10 letters fit
    text(up, 10 - (int)strlen(s), row, s);
}

static void keebart_status(const idle_in_t *in, uint8_t *up) {
    char     s[16];
    uint32_t minutes = in->now / 60000, hours = minutes / 60;
    if (hours > 999) hours = 999, minutes = 59;
    memset(up, 0, WIDE_BUF_SIZE);
    text(up, 0, 0, "Uptime:");
    snprintf(s, sizeof(s), "%3uh%02um", (unsigned)hours, (unsigned)(minutes % 60)), right(up, 1, s);
    text(up, 0, 3, "Avg Speed");
    text(up, 0, 4, "(25 s):");
    snprintf(s, sizeof(s), "%3u.0 WPM", in->wpm), right(up, 5, s);
    uint32_t total = left_keys + right_keys;
    text(up, 0, 7, "Right:");
    snprintf(s, sizeof(s), "%3u %%", (unsigned)(total ? (right_keys * 200 / total + 1) / 2 : 0)), right(up, 8, s);
    for (int k = 0; k < 3; k++) memcpy(up + (11 + k) * WIDE + 20, logo + k * 24, 24);
    text(up, 2, 15, "KEEBART");
}

// ---- the 64x128 dances (dances/), made with fan-cam. One that's switched off is left out of the firmware.
uint8_t wide_cv[128][WIDE / 8]; // what they draw on
#define DANCE(id, draw) \
    case id: { \
        void draw(const idle_in_t *in, uint8_t *up); \
        if (BUILT_IN(id)) draw(in, up); \
        else memset(up, 0, WIDE_BUF_SIZE); \
        return true; \
    }

// ---- Horizon (horizon/), the one it comes with now, and Famyliar (famyliar/): both take a kso_state_t
void vi_sunset_render(const idle_in_t *in, uint8_t *up); // own_vi.c
void vi_outline_render(const idle_in_t *in, uint8_t *up);
void famyliar_render(kso_canvas_t *canvas, const kso_state_t *state);

static uint8_t last_key = 0; // an IDLE_KEY()

// What the last key is called. The keyboard looks it up in its keymap (choc_screen.c); the previews use this.
__attribute__((weak)) void own_key_name(uint8_t key, char *out, int size) {
    static const char *const rows[] = {"`QWERT", "\tASDFG", " ZXCVB", "      ", "YUIOP ", "HJKL; ", "NM,.' ", "      "};
    snprintf(out, size, "%c", rows[(key >> 7) * 4 + (key >> 3 & 3)][key & 7]);
}

static void preset(void (*render)(kso_canvas_t *, const kso_state_t *), const idle_in_t *in, uint8_t *up) {
    static kso_state_t s; // (is_left stays false: the right screen)
    s.wpm           = in->wpm;
    s.left_presses  = left_keys;
    s.right_presses = right_keys;
    s.last_press_ms = left_keys + right_keys ? in->now - in->idle : 0;
    s.now_ms        = in->now;
    if (left_keys + right_keys) own_key_name(last_key, s.last_key, sizeof(s.last_key));
    render((kso_canvas_t *)up, &s);
}

bool own_render(uint8_t screen, const idle_in_t *in, uint8_t *up) {
    static uint32_t last = 0;
    if (in->now != last) // count once a frame, whichever screen is up
        for (int i = 0; i < in->nkeys; i++) last_key = in->keys[i], (*(last_key >> 7 ? &right_keys : &left_keys))++;
    last = in->now;
    switch (screen) {
        case IDLE_HORIZON: preset(kso_preset_render, in, up); return true;
        case IDLE_FAMYLIAR: preset(famyliar_render, in, up); return true;
        case IDLE_KEEBART: keebart_status(in, up); return true;
        case IDLE_VISUNSET:
            if (BUILT_IN(IDLE_VISUNSET)) vi_sunset_render(in, up);
            return true;
        case IDLE_VIOUTLINE:
            if (BUILT_IN(IDLE_VIOUTLINE)) vi_outline_render(in, up);
            return true;
        DANCE(IDLE_WIDEWANNABE, wide_scene_wannabe);
        // the dances
    }
    return false;
}
