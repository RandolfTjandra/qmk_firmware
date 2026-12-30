#pragma once
#include "idle_screens.h"

// Screens only this keyboard has: they use its whole 64x128 screen. The first is numbered on from the shared ones.
enum {
    IDLE_HORIZON = IDLE_SCREENS, // Keebart's default: a moonlit lake; keys send up fireflies, fast typing brings shooting stars
    IDLE_FAMYLIAR, // a black cat in a tarot card: the moon grows as you type faster, and it falls asleep when you stop
    IDLE_KEEBART, // Keebart's older one: time since start-up, typing speed, the right hand's share of the keys
    IDLE_VISUNSET, // a beach at sunset, seen through a giant VI; night falls, the letters light up, and the sun comes up again
    IDLE_VIOUTLINE, // a pen traces a giant VI round its corners up close, then the camera pulls back as the rest draws in
    IDLE_WIDEWANNABE, // WANNABE · Split keyboard, made with fan-cam
    CHOC_SCREENS
};
#define IDLE_COUNT CHOC_SCREENS

// The 64x128 dances among them: 1 to 3 MB each.
#define OWN_MEGA(X) X(IDLE_WIDEWANNABE)

#define WIDE 64
#define WIDE_BUF_SIZE (WIDE * 128 / 8) // upright: 16 rows of 64 bytes, each byte 8 dots down

// Draws one of them into up. False if it isn't one (up is left alone). Call it every frame anyway: it counts keys.
bool own_render(uint8_t screen, const idle_in_t *in, uint8_t *up);
