#include <stdint.h>
#ifndef __wasm__
#    include <stdio.h>
#    include <assert.h>
#    include <string.h>
#endif
static uint32_t cv[128];
#include "art.h"
static inline int wave(int a, int size) {
    int v = sine[(a + 1600) % 160];
    return (v * size + (v < 0 ? -63 : 63)) / 127;
}
static inline void dot(int x, int y, int on) {
    if ((unsigned)x >= 32 || (unsigned)y >= 128) return;
    if (on)
        cv[y] |= 1u << x;
    else
        cv[y] &= ~(1u << x);
}
static inline void line(int x, int y, int u, int v, int on) {
    int dx = u > x ? u - x : x - u, dy = v > y ? v - y : y - v;
    int n = dx > dy ? dx : dy;
    dot(x, y, on);
    for (int i = 1; i <= n; i++)
        dot(x + (u - x) * i / n, y + (v - y) * i / n, on);
}
static inline void stamp(const uint32_t *s, int h, int x, int y, int on) {
    if (x <= -32 || x >= 32) return;
    for (int i = 0; i < h; i++)
        if ((unsigned)(y + i) < 128) {
            uint32_t m = x < 0 ? s[i] >> -x : s[i] << x;
            if (on)
                cv[y + i] |= m;
            else
                cv[y + i] &= ~m;
        }
}
#define draw(s, x, y, on) stamp(s, sizeof(s) / sizeof(uint32_t), x, y, on)
