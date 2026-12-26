// Desktop driver for the camera-girl mockup: writes 128 uint32 rows per 50 ms frame to stdout.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define W 32
#define H 128
static uint32_t cv[H];
static uint32_t sh(uint32_t v, int d) { if (d >= W || d <= -W) return 0; return d >= 0 ? v << d : v >> -d; }
static uint8_t bayer(int c, int r) { static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}; return m[r & 3][c & 3]; }
static uint32_t dither_mask(int r, int level) { uint32_t m = 0; for (int c = 0; c < W; c++) if (bayer(c, r) < level) m |= 1u << c; return m; }
static uint32_t hash(uint32_t x) { x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16; return x; }
static int ease(int t) { return t * t * (768 - 2 * t) / 65536; }
#include "cg.c"
int main(int argc, char **argv) {
    int ms = argc > 1 ? atoi(argv[1]) : CG_LOOP;
    for (int t = 0; t < ms; t += 50) { cg_render((uint32_t)t); fwrite(cv, 4, H, stdout); }
}
