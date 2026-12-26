// Desktop driver: simulates a typing session and writes 128 uint32 rows per 50 ms frame to stdout.
//   main <total_ms> <stop_typing_ms> <rest_after_idle_ms>
// Typing: none for 1 s, ramps to 90 WPM by 4 s, holds, eases off, stops at stop_typing_ms.
#include "kit.h"
#include SCENE
#include "../../../randolf_logo_katakana.h"
int main(int argc, char **argv) {
    int total = argc > 1 ? atoi(argv[1]) : 16000, stop = argc > 2 ? atoi(argv[2]) : 11000, rest_ms = argc > 3 ? atoi(argv[3]) : 3000;
    for (int r = 0; r < H; r++) for (int c = 0; c < W; c++) { int y = 31 - c; if ((uint8_t)randolf_logo_katakana[(y / 8) * 128 + r] >> (y % 8) & 1) logo[r] |= 1u << c; }
    uint32_t last = 0; int acc = 0, wpm = 0;
    for (uint32_t t = 0; t < (uint32_t)total; t += 50) {
        int target = t < 1000 ? 0 : t < 4000 ? (int)(t - 1000) * 90 / 3000 : t < (uint32_t)stop - 2000 ? 90 : t < (uint32_t)stop ? 40 : 0;
        wpm += (target - wpm) / 4 + (target > wpm) - (target < wpm);
        if (wpm < 0) wpm = 0;
        int n = 0;
        if (target > 0) { acc += target * 5 * 50 / 60 + (int)(hash(t) % 600); while (acc >= 1000) acc -= 1000, n++; }
        if (n) last = t;
        uint32_t idle = t - last;
        in_t in = {t, idle, (uint8_t)wpm, n > 0, (uint8_t)n, t > (uint32_t)stop && idle >= (uint32_t)rest_ms};
        memset(cv, 0, sizeof cv);
        scene(&in);
        fwrite(cv, 4, H, stdout);
        fputc(in.rest, stderr); // a rest flag per frame, for the stillness check
    }
}
