// Left (master) screen: layer number + title (images from lib/oled.h, made by
// tools/gen_layers.py) with a scrolling WPM graph above and held-modifier icons underneath.
// Right (secondary) screen: one of eight idle screens (idle_screens.c: living Chiikawa, echo,
// train sign, synthwave, neon, katakana rain, hanko, typing-reactive) with a cyberpunk glitch
// effect, swapping now and then to an "ID card" screen (QR code to GitHub). The idle screen
// changes every hour, or when you type "kai".
// At power-on both screens first play the 開 gate animation for Kai (kai_boot.c), then
// dissolve into their normal content.
#include QMK_KEYBOARD_H
#include "lib/oled.h"
#include "randolf_logo_katakana.h"
#include "randolf_idcard.h"
#include "glitch.h"
#include "mod_icons.h"
#include "wpm_graph.h"
#include "kai_boot.h"
#include "idle_screens.h"
#include "transactions.h"

#ifndef GLITCH_IDLE_MS
#    define GLITCH_IDLE_MS 30000 // stop glitching after this long without typing, so the screen can time out
#endif

// Plays the boot animation into buf for the first few seconds after the screen starts.
// Returns false (and leaves buf alone) once it's over.
static bool boot_frame(uint8_t *buf, const uint8_t *dest, uint32_t now, bool flipped) {
    static uint32_t start;
    static bool     started = false, done = false;
    if (done) return false;
    if (!started) {
        start   = now;
        started = true;
    }
    if (kai_boot_render(buf, dest, now - start, flipped)) return true;
    done = true;
    return false;
}

static const char *const layer_imgs[] = {layer0_img, layer1_img, layer2_img, layer3_img, layer4_img};

#ifndef WPM_SAMPLE_MS
#    define WPM_SAMPLE_MS 1000 // graph scrolls one column per sample (23 columns = ~23 s of history)
#endif

#ifndef LAYER_GLITCH_MS
#    define LAYER_GLITCH_MS 150 // glitch burst length when the layer changes
#endif

static void render_master(void) {
    static uint8_t src[GLITCH_BUF_SIZE], out[GLITCH_BUF_SIZE];
    static uint8_t  last_layer  = 0;
    static uint32_t last_sample = 0;
    uint32_t        now         = timer_read32();

    if (now - last_sample >= WPM_SAMPLE_MS) {
        last_sample = now;
        wpm_graph_push(get_current_wpm());
    }

    uint8_t layer = get_highest_layer(layer_state);
    if (layer >= sizeof(layer_imgs) / sizeof(layer_imgs[0])) layer = 0;
    memcpy(src, layer_imgs[layer], sizeof(src));

    wpm_graph_draw(src);

    uint8_t mods = get_mods() | get_oneshot_mods();
    mod_icons_draw(src, mods & MOD_MASK_CTRL, mods & MOD_MASK_ALT, mods & MOD_MASK_SHIFT, mods & MOD_MASK_GUI);

    // Left screen is mounted the other way round: upright (r, c) = panel (127 - r, c).
    if (boot_frame(out, src, now, true)) {
        last_layer = layer; // no layer-change glitch for whatever layer we booted into
        oled_write_raw((const char *)out, sizeof(out));
        return;
    }

    if (layer != last_layer) {
        last_layer = layer;
        glitch_burst(now, LAYER_GLITCH_MS);
    }
    // Each half runs its own copy of the glitch engine; here it only fires on layer changes.
    glitch_render(out, src, now, false);
    if (!glitch_active()) memcpy(out, src, sizeof(out));
    oled_write_raw((const char *)out, sizeof(out)); // only changed bytes get sent to the screen
}

// Right screen: one of the idle screens (idle_screens.c), swapping now and then (through a
// streak dissolve) to the ID card. The idle screen changes every hour, or when you type "kai".
#define RIGHT_ALT ((const uint8_t *)randolf_idcard)

#ifndef SWAP_MAIN_MS
#    define SWAP_MAIN_MS 15000, 30000 // time on the idle screen before swapping (min, max)
#endif
#ifndef SWAP_ALT_MS
#    define SWAP_ALT_MS 8000, 15000 // time on the ID card before swapping back (min, max)
#endif
#ifndef SWAP_TRANSITION_MS
#    define SWAP_TRANSITION_MS 700
#endif
#ifndef IDLE_SCREEN_MS
#    define IDLE_SCREEN_MS (60UL * 60 * 1000) // next idle screen every hour of uptime
#endif

static uint8_t idle_screen = IDLE_CHIIKAWA; // the left half decides; synced to the right half

// ---- left half: the hourly timer and "kai" ----
static uint32_t idle_screen_since = 0;

// Which idle screens are in the rotation. A screen set to false is still built in, but the
// hourly change and "kai" skip over it. (IDLE_CHIIKAWA is the start screen; keep it on.)
static const bool idle_screen_on[IDLE_SCREENS] = {
    [IDLE_CHIIKAWA] = true, [IDLE_ECHO] = true,     [IDLE_TRAIN] = true,    [IDLE_SYNTH] = true,
    [IDLE_NEON] = true,     [IDLE_RAIN] = true,     [IDLE_HANKO] = true,    [IDLE_REACTIVE] = true,
    [IDLE_CASSETTE] = true, [IDLE_DAY] = true,      [IDLE_SAKURA] = true,   [IDLE_LAVA] = true,
    [IDLE_SCOPE] = true,    [IDLE_PACHINKO] = true, [IDLE_WANTED] = true,   [IDLE_MISSION] = true,
    [IDLE_DRIVE] = false, // sunset drive: too close to synthwave and the skyline for now
    [IDLE_SKYLINE] = true,
};

static void next_idle_screen(void) {
    for (int i = 0; i < IDLE_SCREENS; i++) { // the next one that's switched on
        idle_screen = (idle_screen + 1) % IDLE_SCREENS;
        if (idle_screen_on[idle_screen]) break;
    }
    idle_screen_since = timer_read32();
}

// Typing the word "kai" (on its own, not inside another word) skips to the next screen.
// Only taps count, so holding the home-row mods on A and K doesn't type anything here.
static void kai_track(uint16_t keycode, keyrecord_t *record) {
    static uint8_t word_len = 0;
    static char    last[3];
    if (IS_QK_MOD_TAP(keycode) || IS_QK_LAYER_TAP(keycode)) {
        if (record->tap.count == 0) return; // held as a modifier / layer
        keycode = IS_QK_MOD_TAP(keycode) ? QK_MOD_TAP_GET_TAP_KEYCODE(keycode) : QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);
    }
    if (IS_MODIFIER_KEYCODE(keycode) || IS_QK_MOMENTARY(keycode)) return; // shift etc. don't break a word
    if (keycode < KC_A || keycode > KC_Z) {
        word_len = 0; // space, punctuation, enter, backspace...
        return;
    }
    last[0] = last[1], last[1] = last[2], last[2] = (char)('a' + (keycode - KC_A));
    if (++word_len == 3 && last[0] == 'k' && last[1] == 'a' && last[2] == 'i') next_idle_screen();
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed && is_keyboard_master()) kai_track(keycode, record);
    return true;
}

// ---- syncing the screen number to the right half ----
static void idle_screen_rpc(uint8_t in_len, const void *in, uint8_t out_len, void *out) {
    if (in_len == 1) idle_screen = *(const uint8_t *)in % IDLE_SCREENS;
}

void keyboard_post_init_user(void) {
    transaction_register_rpc(RPC_ID_USER_IDLE_SCREEN, idle_screen_rpc);
}

void housekeeping_task_user(void) {
    if (!is_keyboard_master()) return;
    static uint32_t last_sync = 0;
    static uint8_t  synced    = 0xFF;
    if (timer_elapsed32(idle_screen_since) >= IDLE_SCREEN_MS) next_idle_screen();
    // send when it changes, and every few seconds anyway (in case the right half restarted)
    if (idle_screen != synced || timer_elapsed32(last_sync) > 3000) {
        if (transaction_rpc_send(RPC_ID_USER_IDLE_SCREEN, 1, &idle_screen)) synced = idle_screen;
        last_sync = timer_read32();
    }
}

// ---- right half ----
static void render_secondary(void) {
    static uint8_t  buf[GLITCH_BUF_SIZE];   // what goes to the screen
    static uint8_t  frame[GLITCH_BUF_SIZE]; // the idle screen's current frame
    static uint8_t  snap[GLITCH_BUF_SIZE];  // frozen copy of what a transition is leaving
    static bool     on_card = false, ready = false;
    static uint8_t  shown_screen;
    static uint32_t next_swap, screen_start, last_key;
    uint32_t        now = timer_read32();

    if (!ready) {
        idle_init((const uint8_t *)randolf_logo_katakana);
        idle_seed(now);
        shown_screen = idle_screen;
        screen_start = now;
        last_key     = last_input_activity_time();
    }
    uint32_t  idle = last_input_activity_elapsed();
    bool      key  = last_input_activity_time() != last_key;
    idle_in_t in   = {.t = now - screen_start, .idle = idle, .wpm = get_current_wpm(), .key = key, .rest = idle >= GLITCH_IDLE_MS};
    last_key       = last_input_activity_time();
    idle_render(shown_screen, &in, frame);

    if (boot_frame(buf, frame, now, false)) { // upright (r, c) = panel (r, 31 - c)
        oled_write_raw((const char *)buf, GLITCH_BUF_SIZE);
        screen_start = now; // the idle screen starts once the boot animation is over
        return;
    }
    if (!ready) {
        memcpy(buf, frame, GLITCH_BUF_SIZE);
        glitch_seed(now ^ 0x5eed1234);
        next_swap = now + glitch_random(SWAP_MAIN_MS);
        ready     = true;
    }

    bool active = !in.rest;
    if (!glitch_active()) {
        if (idle_screen != shown_screen) { // next idle screen (hourly, or "kai"): glitch into it
            memcpy(snap, on_card ? RIGHT_ALT : frame, GLITCH_BUF_SIZE);
            shown_screen = idle_screen;
            on_card      = false;
            idle_seed(now); // so the random screens play out differently each time
            screen_start = now;
            in.t         = 0;
            idle_render(shown_screen, &in, frame);
            glitch_transition(now, SWAP_TRANSITION_MS, snap);
            next_swap = now + SWAP_TRANSITION_MS + glitch_random(SWAP_MAIN_MS);
        } else {
            // Most screens swap to the ID card on a timer. Pachinko only goes to it once a
            // round's result has played, and starts a fresh round when the card leaves.
            bool timed = on_card || idle_card_on_timer(shown_screen);
            if (!active && on_card) {
                next_swap = now; // going idle: head back to the idle screen before the screen times out
            } else if (!active || !timed) {
                next_swap = now + glitch_random(SWAP_MAIN_MS); // the swap timer only runs while typing
            }
            bool swap = timed && (int32_t)(now - next_swap) >= 0;
            if (!on_card && active && idle_wants_card(shown_screen)) swap = true;
            if (swap) {
                memcpy(snap, on_card ? RIGHT_ALT : frame, GLITCH_BUF_SIZE);
                on_card = !on_card;
                if (!on_card) { // back from the card: pachinko starts its next round now
                    idle_resume(shown_screen);
                    idle_render(shown_screen, &in, frame);
                }
                glitch_transition(now, SWAP_TRANSITION_MS, snap);
                next_swap = now + SWAP_TRANSITION_MS + (on_card ? glitch_random(SWAP_ALT_MS) : glitch_random(SWAP_MAIN_MS));
            }
        }
    }
    const uint8_t *src = on_card ? RIGHT_ALT : frame;
    glitch_render(buf, src, now, active);
    if (!glitch_active()) memcpy(buf, src, GLITCH_BUF_SIZE); // animated screens change every frame
    oled_write_raw((const char *)buf, GLITCH_BUF_SIZE);     // only changed bytes get sent to the screen
}

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        render_master();
        return false;
    }

    render_secondary();
    return false;
}
