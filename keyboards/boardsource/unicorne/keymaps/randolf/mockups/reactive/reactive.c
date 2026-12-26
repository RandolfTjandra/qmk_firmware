// Preview-only: typing-reactive screen ideas, written against the real idle_screens.c
// helpers (included directly so the static canvas helpers are available). Not in the firmware.
//   cc -std=c11 -O2 -w -I ../.. reactive.c -o .rx && ./.rx <n> > frames.bin
// Writes the upright canvas (128 uint32 rows per frame, bit c = column c), 50 ms per frame.
#include <stdio.h>
#include <stdlib.h>
#include "../../idle_screens.c"
#include "randolf_logo_katakana.h"

// The screens themselves now live in idle_screens.c (built into the firmware, 2026-12-01).

// ---------------------------------------------------------------- harness

typedef void (*screen_fn)(const idle_in_t *);
static const screen_fn fns[] = {screen_pond, screen_fireworks, screen_sand, screen_warp, screen_tape,
                                 screen_seismo, screen_soda, screen_storm, screen_scratch, screen_garden, screen_snow};

static int keyprob(int t) { // % chance of a key per frame: steady, pause, fast, slow, stop
    return t < 1000 ? 0 : t < 6000 ? 30 : t < 7500 ? 0 : t < 13000 ? 55 : t < 15000 ? 12 : 0;
}

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 0, warm = argc > 2 ? atoi(argv[2]) : 0;
    idle_init((const uint8_t *)randolf_logo_katakana);
    idle_seed(7);
    unsigned seed = 11;
    uint8_t  hist[60] = {0};
    uint32_t last_key = 0;
    for (int t = -warm, k = 0; t < 17000; t += 50, k++) {
        int tt  = t < 0 ? 3000 : t; // warm-up: steady typing, frames not written
        int key = 0;
        seed    = seed * 1103515245 + 12345;
        if ((int)((seed >> 16) % 100) < keyprob(tt)) key = 1, last_key = (uint32_t)(t + warm);
        hist[k % 60] = (uint8_t)key;
        int keys = 0;
        for (int i = 0; i < 60; i++) keys += hist[i];
        idle_in_t in = {.t = (uint32_t)(t + warm), .idle = (uint32_t)(t + warm) - last_key, .wpm = (uint8_t)(keys * 4), .key = key, .rest = false};
        fns[n](&in);
        if (t >= 0) fwrite(cv, 4, H, stdout);
    }
    idle_in_t rest = {.t = 999999, .idle = 30000, .wpm = 0, .key = 0, .rest = true}; // stopped typing: still
    for (int i = 0; i < 30; i++) fns[n](&rest), fwrite(cv, 4, H, stdout);
    return 0;
}
