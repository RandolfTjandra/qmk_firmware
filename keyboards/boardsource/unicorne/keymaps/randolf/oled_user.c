// Left (master) screen: layer number + title (images from lib/oled.h, made by
// tools/gen_layers.py) with held-modifier icons underneath.
// Right (secondary) screen: Randolf logo + Chiikawa face with a cyberpunk glitch effect.
#include QMK_KEYBOARD_H
#include "lib/oled.h"
#include "randolf_logo.h"
#include "glitch.h"
#include "mod_icons.h"

#ifndef GLITCH_IDLE_MS
#    define GLITCH_IDLE_MS 30000 // stop glitching after this long without typing, so the screen can time out
#endif

static const char *const layer_imgs[] = {layer0_img, layer1_img, layer2_img, layer3_img, layer4_img};

static void render_master(void) {
    static uint8_t buf[GLITCH_BUF_SIZE];
    uint8_t        layer = get_highest_layer(layer_state);
    if (layer >= sizeof(layer_imgs) / sizeof(layer_imgs[0])) layer = 0;
    memcpy(buf, layer_imgs[layer], sizeof(buf));

    uint8_t mods = get_mods() | get_oneshot_mods();
    mod_icons_draw(buf, mods & MOD_MASK_CTRL, mods & MOD_MASK_ALT, mods & MOD_MASK_SHIFT, mods & MOD_MASK_GUI);
    oled_write_raw((const char *)buf, sizeof(buf)); // only changed bytes get sent to the screen
}

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        render_master();
        return false;
    }

    static uint8_t buf[GLITCH_BUF_SIZE];
    static bool    ready = false;
    if (!ready) {
        memcpy(buf, randolf_logo, GLITCH_BUF_SIZE);
        glitch_seed(timer_read32() ^ 0x5eed1234);
        ready = true;
    }

    bool active = last_input_activity_elapsed() < GLITCH_IDLE_MS;
    glitch_render(buf, (const uint8_t *)randolf_logo, timer_read32(), active);
    oled_write_raw((const char *)buf, GLITCH_BUF_SIZE); // only changed bytes get sent to the screen
    return false;
}
