#pragma once
#include <stdbool.h>
#include <stdint.h>

// Idle animations for the left screen's main layer: once you've stopped typing on main for a
// while, the big layer number and the title ("MAIN") take turns doing a little animation
// (number, then title straight after, then a pause, then number...), each picked at random. They stop before the OLED
// timeout so the screen can still turn off. Spreads the wear on the number and title.
// Pure C (no QMK headers) so tools/preview can run it on a desktop.

#ifndef LANIM_START_MS
#    define LANIM_START_MS 5000 // idle this long on main before the first animation
#endif
#ifndef LANIM_SLOT_MS
#    define LANIM_SLOT_MS 5000 // from a title animation starting to the next number one (the title follows its number straight away)
#endif
#ifndef LANIM_STOP_MS
#    define LANIM_STOP_MS 60000 // no animation runs past this much idle (the screen then times out)
#endif

// Call once with the five layer images (lib/oled.h); the digits and title letters come from them.
void lanim_init(const char *const imgs[5]);

// Draws over buf (the layer image already in it, raw 512-byte left-screen buffer).
// Returns true while an animation is playing.
bool lanim_draw(uint8_t *buf, uint8_t layer, uint32_t idle_ms, uint32_t now);

// For previews: play animation n (0-11 number, 12-19 title) at progress u (0..4096) into buf.
void lanim_play(uint8_t *buf, int n, int u);
