// dancer8: traced from video, frame by frame (roto.py makes roto.h). This file plays her outline against the
// night sky and adds the dust. Whole-number maths only.
#include "roto.h"
#define DUST 24
static int  T, level, clock_, fr; // clock_ = part of the current traced frame already shown (Q8)
static uint32_t seed;
static struct { int x, y, vx, vy, life; } dust[DUST]; // Q8

static void scene(const in_t *in) {
    if (in->t == 0) T = level = clock_ = fr = 0, seed = 1, memset(dust, 0, sizeof dust);
    if (in->rest && in->t) return; // hold the picture so the OLED can time out
    memset(cv, 0, sizeof cv);
    T++;
    int target = in->wpm > 80 ? 80 : in->wpm;
    level += target > level ? 2 : target < level ? -1 : 0;
    bool moved = false;
    clock_ += 256 + level * 64 / 80; // the clip's own speed, up to 25% faster as you type
    while (clock_ >= 256) clock_ -= 256, fr = (fr + 1) % ROTO_FRAMES, moved = true;
    int burst = 0; // a puff of dust as one move becomes the next
    for (int i = 0; i < ROTO_CUTS; i++) if (moved && fr == roto_cut[i]) burst = 9;

    // a few stars
    static const uint8_t star[][2] = {{7, 21}, {12, 5}, {19, 28}, {28, 25}, {31, 27}, {38, 6}, {47, 29}, {54, 2}};
    for (int i = 0; i < 8; i++) if ((T / 6 + i * 11) % 40 > 2) px(star[i][0], star[i][1]);

    // her, with a thin dark edge so stars never touch her
    int top = H - ROTO_ROWS, tr = -1, tc = 0, lr = 0, lc = W;
    for (int r = 0; r < ROTO_ROWS; r++) {
        uint32_t v = r < roto_top[fr] ? 0 : roto[roto_at[fr] + r - roto_top[fr]];
        if (!v) continue;
        int c = __builtin_ctz(v);
        if (tr < 0) tr = r + top, tc = c;
        if (r < ROTO_ROWS * 7 / 10 && c < lc) lc = c, lr = r + top; // furthest reach
        cv[r + top] = (cv[r + top] & ~(v << 1 | v >> 1)) | v;
    }
    for (int r = 121; r < H; r++) // mist along the floor
        for (int c = 0; c < W; c++) {
            int m = (r - 120) * 2 + isin(c * 40 + T * 5) / 110;
            if (bayer(c, r) < m) px(r, c); else if (r > 123) unpx(r, c);
        }
    // dust off her fingertips; every key throws a little more
    int want = (T % 5 == 0) + (in->nkeys > 3 ? 6 : in->nkeys * 2) + burst;
    for (int i = 0; i < DUST; i++) {
        if (dust[i].life <= 0 && want > 0) {
            uint32_t h = hash(seed++);
            bool     k = h & 1;
            dust[i].x = (k ? tc : lc) * 256, dust[i].y = (k ? tr : lr) * 256;
            dust[i].vx = (int)(h >> 4 & 127) - 74, dust[i].vy = (int)(h >> 12 & 63) - 56, dust[i].life = 22 + (h >> 20 & 15), want--;
        }
        if (dust[i].life <= 0) continue;
        dust[i].life--, dust[i].x += dust[i].vx, dust[i].y += dust[i].vy, dust[i].vy += 2;
        if (dust[i].life < 10 && (hash((uint32_t)(i * 97 + dust[i].life / 2)) & 1)) continue;
        px(dust[i].y >> 8, dust[i].x >> 8);
    }
}
