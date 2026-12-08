#pragma once
#include <stdbool.h>
#include <stdint.h>

// OLED burn-in protection ("pixel orbit"): the whole picture drifts one pixel at a time around
// a small grid, so pixels that are lit on every screen (names, layer numbers, borders) share
// the wear with their neighbours instead of burning a sharp outline in.
// Pure C (no QMK headers) so tools/preview/burnin_audit.c can measure it on a desktop.

#ifndef BURNIN_STEP_MS
#    define BURNIN_STEP_MS 60000 // one-pixel step this often, counting only time spent typing
#endif
#ifndef BURNIN_RANGE
#    define BURNIN_RANGE 2 // drift up to this many pixels each way, in both directions
#endif

typedef struct {
    uint32_t active_ms, last;
    uint16_t step;
    bool     started;
} burnin_t;

// Call every frame. The orbit only advances while `active` (typing), because any change on
// the screen keeps QMK's OLED timeout from turning it off.
void burnin_update(burnin_t *b, uint32_t now, bool active);

// Shifts a raw 512-byte panel buffer (128 x 32, 8-pixel pages) by the current offset.
// Pixels pushed off the edge are dropped; the edge they leave is dark.
void burnin_apply(const burnin_t *b, uint8_t *buf);

void burnin_offset(const burnin_t *b, int *dx, int *dy); // panel x (0..127) / y (0..31) offset
