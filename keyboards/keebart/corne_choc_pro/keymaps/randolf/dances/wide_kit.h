// Helpers for the 64x128 dances (dances/<name>/scene.c, made with fan-cam). Whole numbers only.
// cv[r] is a row from the top, 8 bytes, the leftmost dot in the lowest bit. The dances share it.
#pragma once
#pragma GCC diagnostic ignored "-Wunused-function"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "../choc_screens.h"
#define W WIDE
#define H 128
typedef idle_in_t in_t;
extern uint8_t wide_cv[H][W / 8];
#define cv wide_cv
static inline void     px(int r, int c) { if (r >= 0 && r < H && c >= 0 && c < W) cv[r][c >> 3] |= 1u << (c & 7); }
static inline bool     getpx(int r, int c) { return r >= 0 && r < H && c >= 0 && c < W && (cv[r][c >> 3] >> (c & 7) & 1); }
static inline uint8_t  bayer(int c, int r) { static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}; return m[r & 3][c & 3]; }
static inline uint32_t hash(uint32_t x) { x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16; return x; }
static inline int isin(int a) { // a: 0..1023 = one turn; returns -256..256
    static const int16_t q[65] = {0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,256,256,256};
    a &= 1023; int s = 1; if (a >= 512) a -= 512, s = -1; if (a > 256) a = 512 - a;
    int i = a >> 2, f = a & 3; return s * (q[i] + ((q[i + 1 < 65 ? i + 1 : 64] - q[i]) * f >> 2));
}
static inline void wide_out(uint8_t *up) { // the finished picture, the way the screen takes it
    memset(up, 0, WIDE_BUF_SIZE);
    for (int r = 0; r < H; r++)
        for (int b = 0; b < W / 8; b++)
            for (uint32_t v = cv[r][b], c = b * 8; v; v >>= 1, c++)
                if (v & 1) up[r / 8 * W + c] |= 1u << (r & 7);
}
