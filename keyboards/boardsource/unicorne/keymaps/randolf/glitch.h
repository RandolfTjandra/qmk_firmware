#pragma once
#include <stdbool.h>
#include <stdint.h>

#define GLITCH_BUF_SIZE 512 // 128x32 raw OLED buffer

#ifndef GLITCH_MIN_GAP_MS
#    define GLITCH_MIN_GAP_MS 2500 // clean time between bursts
#endif
#ifndef GLITCH_MAX_GAP_MS
#    define GLITCH_MAX_GAP_MS 6000
#endif
#ifndef GLITCH_MIN_BURST_MS
#    define GLITCH_MIN_BURST_MS 200 // length of a glitch burst
#endif
#ifndef GLITCH_MAX_BURST_MS
#    define GLITCH_MAX_BURST_MS 600
#endif
#ifndef GLITCH_FRAME_MS
#    define GLITCH_FRAME_MS 50 // new distortion every N ms during a burst
#endif

void glitch_seed(uint32_t seed);

// Start a milder glitch burst right now, lasting ms (e.g. on a layer change).
void glitch_burst(uint32_t now, uint16_t ms);

// Start a transition right now: the screen dissolves into streaks and comes out as the
// image passed to glitch_render() from now on; from is the image being left.
void glitch_transition(uint32_t now, uint16_t ms, const uint8_t *from);

// Random number in [lo, hi], from the glitch engine's generator.
uint32_t glitch_random(uint32_t lo, uint32_t hi);

// True while a burst (or transition) is running.
bool glitch_active(void);

// Writes the current frame into buf. Returns true when buf changed.
// allow_glitch=false holds the clean logo (e.g. while idle, so the screen can time out).
bool glitch_render(uint8_t *buf, const uint8_t *logo, uint32_t now, bool allow_glitch);
