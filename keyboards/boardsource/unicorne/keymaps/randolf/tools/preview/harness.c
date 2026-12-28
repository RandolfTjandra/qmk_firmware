// Runs one right-screen idle screen from the real idle_screens.c on a desktop and writes its
// raw frames (512 bytes each, 50 ms apart) to stdout, with a simulated typing session.
// Built and used by tools/preview/render.py:  harness <screen> <ms> <stop_typing_ms>
#include <stdio.h>
#include <stdlib.h>
#include "idle_screens.h"
#include "randolf_logo_katakana.h"
#ifdef CHOC
#    include "choc_screens.h" // the screens only that keyboard has: 1024 bytes a frame
#endif

// A plausible key: home row and space most, the corners least (for the heatmap and stats).
static uint8_t next_key(unsigned r) {
    static const uint8_t keys[] = {
        IDLE_KEY(1, 3, 0), IDLE_KEY(1, 3, 0), IDLE_KEY(1, 3, 0), IDLE_KEY(0, 0, 3), IDLE_KEY(0, 0, 3), IDLE_KEY(0, 1, 1), IDLE_KEY(0, 1, 1),
        IDLE_KEY(0, 0, 5), IDLE_KEY(1, 0, 2), IDLE_KEY(1, 0, 3), IDLE_KEY(1, 1, 5), IDLE_KEY(0, 1, 2), IDLE_KEY(1, 1, 0), IDLE_KEY(0, 0, 4),
        IDLE_KEY(0, 1, 3), IDLE_KEY(1, 1, 4), IDLE_KEY(0, 2, 3), IDLE_KEY(1, 0, 1), IDLE_KEY(1, 2, 1), IDLE_KEY(0, 1, 4), IDLE_KEY(1, 0, 0),
        IDLE_KEY(0, 2, 4), IDLE_KEY(1, 0, 4), IDLE_KEY(1, 2, 0), IDLE_KEY(0, 1, 0), IDLE_KEY(1, 0, 5), IDLE_KEY(0, 2, 1), IDLE_KEY(1, 2, 3)};
    return keys[r % sizeof(keys)];
}

int main(int argc, char **argv) {
    if (argc < 4) return fprintf(stderr, "usage: harness <screen> <ms> <stop_typing_ms>\n"), 1;
    int screen = atoi(argv[1]), ms = atoi(argv[2]), stop = atoi(argv[3]);
    idle_init((const uint8_t *)randolf_logo_katakana);
    idle_seed(7);
    uint8_t  raw[512];
    uint32_t last_key = 0;
    unsigned seed     = 7, kseed = 11;
    for (int t = 0; t < ms; t += 50) {
        int typing = t >= 500 && t < stop, wpm;
        if (screen == IDLE_REACTIVE || screen >= IDLE_POND) // typing-reactive: ramp up, hold, slow down
            wpm = t < 500 ? 0 : t < 2500 ? (t - 500) * 120 / 2000 : t < stop - 1500 ? 120 : t < stop ? 50 : 0;
        else
            wpm = typing ? 70 : 0;
        int     key = 0;
        uint8_t pos = 0;
        if (typing) {
            seed = seed * 1103515245 + 12345;
            if ((int)((seed >> 16) % 100) < (wpm > 80 ? 70 : 40)) key = 1, last_key = (uint32_t)t;
            kseed = kseed * 1103515245 + 12345; // its own sequence, so the other screens' previews don't change
            pos   = next_key(kseed >> 16);
        }
        uint32_t  idle = (uint32_t)t - last_key;
        idle_in_t in   = {.t = (uint32_t)t, .idle = idle, .wpm = (uint8_t)wpm, .key = key, .rest = idle >= 60000,
                          .now = (uint32_t)t + 1, .nkeys = (uint8_t)key, .keys = &pos};
        idle_render((uint8_t)screen, &in, raw);
        if (screen == IDLE_PACHINKO && idle_wants_card(IDLE_PACHINKO)) idle_resume(IDLE_PACHINKO); // no ID card here
#ifdef CHOC
        if (screen >= IDLE_SCREENS) {
            uint8_t wide[1024];
            own_render((uint8_t)screen, &in, wide);
            fwrite(wide, 1, sizeof wide, stdout);
            continue;
        }
#endif
        fwrite(raw, 1, 512, stdout);
    }
    return 0;
}
