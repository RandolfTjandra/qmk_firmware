// Cyberpunk-style glitch effect for a 128x32 raw OLED logo.
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.
#include "glitch.h"
#include <string.h>

#define W 128
#define PAGES 4
#define H (PAGES * 8)

static uint32_t rng_state = 0x9e3779b9;

static uint32_t rnd(void) { // xorshift32
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}

static int rnd_range(int lo, int hi) { // inclusive
    return lo + (int)(rnd() % (uint32_t)(hi - lo + 1));
}

static bool chance(int percent) {
    return (int)(rnd() % 100) < percent;
}

// Shift rows [y0, y0 + h) horizontally by dx pixels (clipped, not wrapped).
static void shift_band(uint8_t *buf, const uint8_t *src, int y0, int h, int dx) {
    for (int p = 0; p < PAGES; p++) {
        uint8_t mask = 0;
        for (int y = y0; y < y0 + h && y < H; y++) {
            if (y / 8 == p) mask |= (uint8_t)(1 << (y % 8));
        }
        if (!mask) continue;
        for (int x = 0; x < W; x++) {
            int     sx = x - dx;
            uint8_t s  = (sx >= 0 && sx < W) ? src[p * W + sx] : 0;
            buf[p * W + x] = (uint8_t)((buf[p * W + x] & ~mask) | (s & mask));
        }
    }
}

// OR a shifted copy of rows [y0, y0 + h) on top: a "chromatic split" ghost.
static void ghost_band(uint8_t *buf, const uint8_t *src, int y0, int h, int dx) {
    for (int p = 0; p < PAGES; p++) {
        uint8_t mask = 0;
        for (int y = y0; y < y0 + h && y < H; y++) {
            if (y / 8 == p) mask |= (uint8_t)(1 << (y % 8));
        }
        if (!mask) continue;
        for (int x = 0; x < W; x++) {
            int sx = x - dx;
            if (sx >= 0 && sx < W) buf[p * W + x] |= (uint8_t)(src[p * W + sx] & mask);
        }
    }
}

static void invert_band(uint8_t *buf, int x0, int w, int y0, int h) {
    for (int y = y0; y < y0 + h && y < H; y++) {
        for (int x = x0; x < x0 + w && x < W; x++) {
            buf[(y / 8) * W + x] ^= (uint8_t)(1 << (y % 8));
        }
    }
}

static void static_noise(uint8_t *buf, int dashes) {
    for (int i = 0; i < dashes; i++) {
        int y = rnd_range(0, H - 1), x = rnd_range(0, W - 1), len = rnd_range(2, 14);
        for (int k = 0; k < len && x + k < W; k++) {
            buf[(y / 8) * W + x + k] |= (uint8_t)(1 << (y % 8));
        }
    }
}

static void make_glitch_frame(uint8_t *buf, const uint8_t *logo) {
    memcpy(buf, logo, GLITCH_BUF_SIZE);

    if (chance(12)) { // hard tear: the whole logo jumps sideways
        memset(buf, 0, GLITCH_BUF_SIZE);
        shift_band(buf, logo, 0, H, rnd_range(-10, 10));
    }

    int bands = rnd_range(2, 4);
    for (int i = 0; i < bands; i++) {
        int dx = rnd_range(-14, 14);
        if (dx == 0) dx = 6;
        shift_band(buf, logo, rnd_range(0, H - 2), rnd_range(1, 6), dx);
    }
    if (chance(40)) ghost_band(buf, logo, rnd_range(0, H / 2), rnd_range(8, 20), rnd_range(2, 4) * (chance(50) ? 1 : -1));
    if (chance(25)) invert_band(buf, rnd_range(0, 80), rnd_range(10, 48), rnd_range(0, H - 4), rnd_range(2, 5));
    if (chance(35)) static_noise(buf, rnd_range(2, 8));
}

static enum { CLEAN, BURST } state = CLEAN;
static uint32_t next_event = 0;
static uint32_t burst_end  = 0;
static bool     started    = false;

void glitch_seed(uint32_t seed) {
    rng_state = seed ? seed : 0x9e3779b9;
}

bool glitch_render(uint8_t *buf, const uint8_t *logo, uint32_t now, bool allow_glitch) {
    if (!started) {
        started    = true;
        next_event = now + 1500;
    }
    if (state == BURST) {
        if ((int32_t)(now - burst_end) >= 0 || !allow_glitch) {
            state      = CLEAN;
            next_event = now + (uint32_t)rnd_range(GLITCH_MIN_GAP_MS, GLITCH_MAX_GAP_MS);
            memcpy(buf, logo, GLITCH_BUF_SIZE);
            return true;
        }
        if ((int32_t)(now - next_event) >= 0) {
            make_glitch_frame(buf, logo);
            next_event = now + GLITCH_FRAME_MS;
            return true;
        }
        return false;
    }
    // CLEAN
    if (allow_glitch && (int32_t)(now - next_event) >= 0) {
        state      = BURST;
        burst_end  = now + (uint32_t)rnd_range(GLITCH_MIN_BURST_MS, GLITCH_MAX_BURST_MS);
        next_event = now;
        return glitch_render(buf, logo, now, allow_glitch);
    }
    if (!allow_glitch) next_event = now + 1500; // first glitch comes soon after you start typing again
    return false;
}
