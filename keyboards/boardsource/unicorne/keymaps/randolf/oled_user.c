// Left (master) screen: layer number + title (images from lib/oled.h, made by
// tools/gen_layers.py) with a scrolling WPM graph above and held-modifier icons underneath.
// Right (secondary) screen: ランドルフ + Chiikawa logo with a cyberpunk glitch effect, swapping
// now and then to an "ID card" screen (QR code to GitHub).
#include QMK_KEYBOARD_H
#include "lib/oled.h"
#include "randolf_logo_katakana.h"
#include "randolf_idcard.h"
#include "glitch.h"
#include "mod_icons.h"
#include "wpm_graph.h"

#ifndef GLITCH_IDLE_MS
#    define GLITCH_IDLE_MS 30000 // stop glitching after this long without typing, so the screen can time out
#endif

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

    if (layer != last_layer) {
        last_layer = layer;
        glitch_burst(now, LAYER_GLITCH_MS);
    }
    // Each half runs its own copy of the glitch engine; here it only fires on layer changes.
    glitch_render(out, src, now, false);
    if (!glitch_active()) memcpy(out, src, sizeof(out));
    oled_write_raw((const char *)out, sizeof(out)); // only changed bytes get sent to the screen
}

// Right screen: the main logo, swapping now and then (through a streak dissolve) to the ID card.
#define RIGHT_MAIN ((const uint8_t *)randolf_logo_katakana) // for the signature: include randolf_logo_signature.h, use randolf_logo_signature
#define RIGHT_ALT ((const uint8_t *)randolf_idcard)

#ifndef SWAP_MAIN_MS
#    define SWAP_MAIN_MS 15000, 30000 // time on the main logo before swapping (min, max)
#endif
#ifndef SWAP_ALT_MS
#    define SWAP_ALT_MS 8000, 15000 // time on the ID card before swapping back (min, max)
#endif
#ifndef SWAP_TRANSITION_MS
#    define SWAP_TRANSITION_MS 700
#endif

static void render_secondary(void) {
    static uint8_t        buf[GLITCH_BUF_SIZE];
    static const uint8_t *shown = RIGHT_MAIN;
    static uint32_t       next_swap;
    static bool           ready = false;
    uint32_t              now   = timer_read32();
    if (!ready) {
        memcpy(buf, shown, GLITCH_BUF_SIZE);
        glitch_seed(now ^ 0x5eed1234);
        next_swap = now + glitch_random(SWAP_MAIN_MS);
        ready     = true;
    }

    bool active = last_input_activity_elapsed() < GLITCH_IDLE_MS;
    if (!glitch_active()) {
        if (!active && shown != RIGHT_MAIN) {
            next_swap = now; // going idle: head back to the main logo before the screen times out
        } else if (!active) {
            next_swap = now + glitch_random(SWAP_MAIN_MS); // the swap timer only runs while typing
        }
        if ((int32_t)(now - next_swap) >= 0) {
            const uint8_t *from = shown;
            shown               = shown == RIGHT_MAIN ? RIGHT_ALT : RIGHT_MAIN;
            glitch_transition(now, SWAP_TRANSITION_MS, from);
            next_swap = now + SWAP_TRANSITION_MS + (shown == RIGHT_MAIN ? glitch_random(SWAP_MAIN_MS) : glitch_random(SWAP_ALT_MS));
        }
    }
    glitch_render(buf, shown, now, active);
    oled_write_raw((const char *)buf, GLITCH_BUF_SIZE); // only changed bytes get sent to the screen
}

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        render_master();
        return false;
    }

    render_secondary();
    return false;
}
