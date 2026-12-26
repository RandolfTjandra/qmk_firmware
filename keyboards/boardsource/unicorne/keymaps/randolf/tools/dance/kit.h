// Drawing helpers for running a screen on the desktop, the same as the keymap has on the board.
// A scene file defines:   static void scene(const in_t *in);   which draws one frame into cv[].
// Seated view: 32 wide x 128 tall, cv[r] bit c = column c (c = 0 is the left edge from your seat).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define W 32
#define H 128
typedef struct {
    uint32_t t;    // ms since this screen was shown
    uint32_t idle; // ms since the last keypress
    uint8_t  wpm;  // current typing speed (0..~120)
    bool     key;  // a key was pressed since the previous frame
    uint8_t  nkeys; // how many keys since the previous frame
    bool     rest; // idle long enough: the screen MUST hold still (so the OLED can time out)
    bool     song; // the dance's song is playing: show the frame for song_ms
    int32_t  song_ms; // how far into the dance the music is
} in_t;
static uint32_t cv[H];
static bool idle_playing; // a dance sets it until its last frame; don't rest while it's set
static uint32_t logo[H]; // ランドルフ katakana logo (+ Chiikawa face at rows 2..30), upright, loaded by the driver
static inline void     px(int r, int c) { if (r >= 0 && r < H && c >= 0 && c < W) cv[r] |= 1u << c; }
static inline void     unpx(int r, int c) { if (r >= 0 && r < H && c >= 0 && c < W) cv[r] &= ~(1u << c); }
static inline bool     getpx(int r, int c) { return r >= 0 && r < H && c >= 0 && c < W && (cv[r] >> c & 1); }
static inline uint32_t sh(uint32_t v, int d) { if (d >= W || d <= -W) return 0; return d >= 0 ? v << d : v >> -d; }
static inline uint8_t  bayer(int c, int r) { static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}; return m[r & 3][c & 3]; }
static inline uint32_t dither_mask(int r, int level) { uint32_t m = 0; for (int c = 0; c < W; c++) if (bayer(c, r) < level) m |= 1u << c; return m; } // level 0..16
static inline uint32_t hash(uint32_t x) { x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16; return x; }
static inline int      ease(int t) { return t * t * (768 - 2 * t) / 65536; } // 0..256 -> 0..256 smoothstep
static int isin(int a) { // a: 0..1023 = one turn; returns -256..256 (integer, no FPU)
    static const int16_t q[65] = {0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,256,256,256};
    a &= 1023; int s = 1; if (a >= 512) a -= 512, s = -1; if (a > 256) a = 512 - a;
    int i = a >> 2, f = a & 3; return s * (q[i] + ((q[i + 1 < 65 ? i + 1 : 64] - q[i]) * f >> 2));
}
static int icos(int a) { return isin(a + 256); }
static void line(int r0, int c0, int r1, int c1) { int dr = abs(r1 - r0), dc = abs(c1 - c0), sr = r0 < r1 ? 1 : -1, sc = c0 < c1 ? 1 : -1, e = dc - dr; for (;;) { px(r0, c0); if (r0 == r1 && c0 == c1) break; int e2 = 2 * e; if (e2 > -dr) e -= dr, c0 += sc; if (e2 < dc) e += dc, r0 += sr; } }
