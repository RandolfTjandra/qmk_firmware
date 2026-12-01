// Runs one right-screen idle screen from the real idle_screens.c on a desktop and writes its
// raw frames (512 bytes each, 50 ms apart) to stdout, with a simulated typing session.
// Built and used by tools/preview/render.py:  harness <screen> <ms> <stop_typing_ms>
#include <stdio.h>
#include <stdlib.h>
#include "idle_screens.h"
#include "randolf_logo_katakana.h"

int main(int argc, char **argv) {
    if (argc < 4) return fprintf(stderr, "usage: harness <screen> <ms> <stop_typing_ms>\n"), 1;
    int screen = atoi(argv[1]), ms = atoi(argv[2]), stop = atoi(argv[3]);
    idle_init((const uint8_t *)randolf_logo_katakana);
    idle_seed(7);
    uint8_t  raw[512];
    uint32_t last_key = 0;
    unsigned seed     = 7;
    for (int t = 0; t < ms; t += 50) {
        int typing = t >= 500 && t < stop, wpm;
        if (screen == IDLE_REACTIVE || screen >= IDLE_POND) // typing-reactive: ramp up, hold, slow down
            wpm = t < 500 ? 0 : t < 2500 ? (t - 500) * 120 / 2000 : t < stop - 1500 ? 120 : t < stop ? 50 : 0;
        else
            wpm = typing ? 70 : 0;
        int key = 0;
        if (typing) {
            seed = seed * 1103515245 + 12345;
            if ((int)((seed >> 16) % 100) < (wpm > 80 ? 70 : 40)) key = 1, last_key = (uint32_t)t;
        }
        uint32_t  idle = (uint32_t)t - last_key;
        idle_in_t in   = {.t = (uint32_t)t, .idle = idle, .wpm = (uint8_t)wpm, .key = key, .rest = idle >= 30000};
        idle_render((uint8_t)screen, &in, raw);
        if (screen == IDLE_PACHINKO && idle_wants_card(IDLE_PACHINKO)) idle_resume(IDLE_PACHINKO); // no ID card here
        fwrite(raw, 1, 512, stdout);
    }
    return 0;
}
