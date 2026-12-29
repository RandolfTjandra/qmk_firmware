// Plays one right-screen idle screen live for the screen picker: the real firmware code, driven from the page.
//   live <screen> <seed>
// Each line on stdin is  "<frames> <auto wpm> <key> <key> ..."  (keys are IDLE_KEY()s, pressed at the first frame;
// auto wpm types by itself; -1 = no typing, but never go to rest). It moves on that many 50 ms frames and writes the last one: 512 bytes of picture,
// then 8 bytes: the time in ms (4, little-endian), typing speed, at rest, 0, 0.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "idle_screens.h"
#include "randolf_logo_katakana.h"
#ifdef CHOC
#    include "choc_screens.h" // the screens only that keyboard has: 1024 bytes of picture instead of 512
#endif

enum { FRAME = 50, WINDOW = 60 }; // typing speed is counted over the last 3 s

int main(int argc, char **argv) {
    if (argc < 3) return fprintf(stderr, "usage: live <screen> <seed>\n"), 1;
    int      screen = atoi(argv[1]), wpm = 0, presses[WINDOW] = {0};
    uint32_t t = 0, last_key = 0, f = 0;
    char     line[512];
    uint8_t  raw[512] = {0}, wide[1024] = {0};
    srand((unsigned)atoi(argv[2]));
    idle_init((const uint8_t *)randolf_logo_katakana);
    idle_seed((uint32_t)atoi(argv[2]));
    while (fgets(line, sizeof line, stdin)) {
        char   *p = line;
        int     n = (int)strtol(p, &p, 10), autowpm = (int)strtol(p, &p, 10), nkeys = 0;
        uint8_t keys[32], rest = 0;
        for (char *e; nkeys < 31; p = e) {
            long k = strtol(p, &e, 10);
            if (e == p) break;
            keys[nkeys++] = (uint8_t)k;
        }
        for (int i = 0; i < n; i++, t += FRAME, f++) {
            if (i) nkeys = 0;
            if (rand() % 12000 < autowpm * 50) keys[nkeys++] = rand() % 5 ? IDLE_KEY(rand() % 2, rand() % 3, 1 + rand() % 4) : IDLE_KEY(1, 3, 0); // 5 keys a word
            presses[f % WINDOW] = nkeys;
            if (nkeys) last_key = t;
            int sum = 0;
            for (int k = 0; k < WINDOW; k++) sum += presses[k];
            sum = sum * 4 > 200 ? 200 : sum * 4;
            wpm += sum > wpm ? (sum - wpm + 7) / 8 : -((wpm - sum + 7) / 8); // eases like the keyboard's own count
            if (autowpm < 0 && t - last_key > 1000) last_key = t - 1000; // stay awake
            uint32_t  idle = t - last_key;
            idle_in_t in   = {.t = t, .idle = idle, .wpm = (uint8_t)wpm, .key = nkeys > 0, .rest = idle >= 60000 && !idle_playing,
                              .now = t + 1, .nkeys = (uint8_t)nkeys, .keys = keys};
            idle_render((uint8_t)screen, &in, raw);
            if (idle_wants_card((uint8_t)screen)) idle_resume((uint8_t)screen); // no ID card here
#ifdef CHOC
            if (screen >= IDLE_SCREENS && (!in.rest || !f)) own_render((uint8_t)screen, &in, wide);
#endif
            rest = in.rest;
        }
        uint8_t tail[8] = {(uint8_t)t, (uint8_t)(t >> 8), (uint8_t)(t >> 16), (uint8_t)(t >> 24), (uint8_t)wpm, rest};
        screen >= IDLE_SCREENS ? fwrite(wide, 1, sizeof wide, stdout) : fwrite(raw, 1, sizeof raw, stdout), fwrite(tail, 1, sizeof tail, stdout), fflush(stdout);
    }
    return 0;
}
