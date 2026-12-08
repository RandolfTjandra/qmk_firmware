#include "burnin.h"

#define SIDE (2 * BURNIN_RANGE + 1)
#define SPOTS (SIDE * SIDE)
#define CYCLE (2 * SPOTS - 2) // snake through the grid and back, so every step is one pixel

void burnin_update(burnin_t *b, uint32_t now, bool active) {
    if (!b->started) {
        b->started = true;
        b->last    = now;
        b->step    = SPOTS / 2; // start in the middle of the grid: no offset
    }
    if (active) b->active_ms += now - b->last;
    b->last = now;
    while (b->active_ms >= BURNIN_STEP_MS) {
        b->active_ms -= BURNIN_STEP_MS;
        b->step = (uint16_t)((b->step + 1) % CYCLE);
    }
}

void burnin_offset(const burnin_t *b, int *dx, int *dy) {
    int i = b->step < SPOTS ? b->step : CYCLE - b->step;
    int row = i / SIDE, col = i % SIDE;
    if (row & 1) col = SIDE - 1 - col;
    *dx = col - BURNIN_RANGE;
    *dy = row - BURNIN_RANGE;
}

void burnin_apply(const burnin_t *b, uint8_t *buf) {
    static uint32_t col[128];
    int             dx, dy;
    burnin_offset(b, &dx, &dy);
    if (!dx && !dy) return;
    for (int x = 0; x < 128; x++)
        col[x] = buf[x] | (uint32_t)buf[128 + x] << 8 | (uint32_t)buf[256 + x] << 16 | (uint32_t)buf[384 + x] << 24;
    for (int x = 0; x < 128; x++) {
        int      sx = x - dx;
        uint32_t v  = sx >= 0 && sx < 128 ? col[sx] : 0;
        v           = dy >= 0 ? v << dy : v >> -dy;
        buf[x] = (uint8_t)v, buf[128 + x] = (uint8_t)(v >> 8), buf[256 + x] = (uint8_t)(v >> 16), buf[384 + x] = (uint8_t)(v >> 24);
    }
}
