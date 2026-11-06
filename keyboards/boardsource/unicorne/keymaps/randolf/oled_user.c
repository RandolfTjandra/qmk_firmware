// Right (secondary) screen: Randolf logo + Chiikawa face with a cyberpunk glitch effect.
// Left (master) screen is unchanged: the keyboard's layer display.
#include QMK_KEYBOARD_H
#include "randolf_logo.h"
#include "glitch.h"

#ifndef GLITCH_IDLE_MS
#    define GLITCH_IDLE_MS 30000 // stop glitching after this long without typing, so the screen can time out
#endif

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        return true; // let unicorne.c draw the layer screen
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
