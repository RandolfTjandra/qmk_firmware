// ramen: a steaming bowl seen from the side (nori, chashu, egg half, naruto, pattern band).
// Steam curls rise and fade with dither; now and then chopsticks lift a bundle of curly noodles,
// which stretch, sway and drip, then lower them again. Typing = livelier steam and quicker lifts.
// At rest the chopsticks sit in the bowl and everything holds still. Integer maths only.
#include "art.h"

static uint32_t clk;      // animation time in ms (frozen at rest)
static int heat;          // 0..256, eased from typing speed
static uint32_t lift_t0;  // when the current lift started (ms of clk)
static uint32_t next_lift = 2500;
static int lift_len = 4200;

typedef struct { int16_t r, c; int8_t on; } drip_t;
static drip_t drips[6];

// ---- steam: thin sinuous wisps travelling upward, thinning out with height ----
static void steam(void) {
    static const int8_t base[3] = {9, 17, 24};
    int wisps = 2 + (heat > 90);
    for (int k = 0; k < wisps; k++) {
        int b = base[k], speed = 22 + heat / 10;                 // px/s upward
        int ph = (int)(clk * speed / 1000);
        int prev = -100;
        for (int r = 80; r >= 4; r--) {
            int h = 82 - r;                                       // height above the broth
            int amp = 1 + h * (3 + heat / 100) / 40;              // curls widen as they rise
            int a = (r + ph) * 28 + k * 300;
            int c = b + amp * isin(a) / 256 + isin(a / 3 + k * 200) * h / (256 * 28);
            // brightness: packets of steam travelling up, fading with height
            int pk = isin((r + ph) * 10 + k * 170);               // -256..256
            int lv = 11 - h / 5 + pk / 32 + heat / 64;
            if (lv <= 0) { prev = -100; continue; }
            if (lv > 10) lv = 10;
            int c0 = prev == -100 ? c : prev, lo = c0 < c ? c0 : c, hi = c0 < c ? c : c0;
            int wid = h / 22;                                     // wisps soften and spread as they rise
            for (int x = lo - wid - 1; x <= hi + wid + 1; x++) {
                int l = x < lo - wid || x > hi + wid ? lv / 3 : (x < lo || x > hi ? lv * 2 / 3 : lv);
                if (bayer(x, r) < l) px(r, x);
            }
            prev = c;
        }
    }
}

// ---- chopsticks + noodles ----
static int lp16, lv16; // lift position (x16) 0..4096 and its velocity: a soft spring, so moves ease in and out
static void lift_step(const in_t *in) {
    int e = lift_t0 ? (int)(clk - lift_t0) : 1 << 30, up_hold = lift_len * 6 / 10;
    int target = e < up_hold && in->idle < 700 ? 4096 : 0;   // stop typing -> sticks go back down
    if (target && e > lift_len * 3 / 10) target -= (isin(e / 2) + 256) * 2; // small bob while holding
    lv16 += (target - lp16) / 40 - lv16 / 5;
    lp16 += lv16;
    if (lp16 < 0) lp16 = 0, lv16 = 0;
    if (!target && lp16 < 24 && abs(lv16) < 8) lp16 = lv16 = 0; // settle exactly
}

static void stick(int r0, int c0, int r1, int c1, int pass) { // pass 0: dark border, 1: the stick
    int dr = abs(r1 - r0), dc = abs(c1 - c0), sr = r0 < r1 ? 1 : -1, sc = c0 < c1 ? 1 : -1, e = dc - dr;
    for (;;) {
        if (r0 < BROTH_ROW - 1) { if (pass) px(r0, c0); else { unpx(r0, c0 - 1); unpx(r0, c0 + 1); } }
        if (r0 == r1 && c0 == c1) break;
        int e2 = 2 * e; if (e2 > -dr) e -= dr, c0 += sc; if (e2 < dc) e += dc, r0 += sr;
    }
}
static void chopsticks(int tr, int tc) { // two sticks held from off-screen top right, meeting at the tips
    for (int pass = 0; pass < 2; pass++)
        for (int s = 0; s < 2; s++) stick(tr - s, tc + s * 2, tr - s - 64, tc + 26 + s * 3, pass);
}

static void noodles(int tr, int tc, int lp) {
    // 4 curly strands hanging from the tips; long ones still dip into the broth
    static const int8_t len[3] = {36, 42, 31}, off[3] = {-2, 0, 2};
    int sway = isin((int)(clk / 3)) * (1 + heat / 128);
    for (int k = 0; k < 3; k++) {
        int L = len[k] * (200 + lp / 4) / 256;                     // stretch as they come up
        int pc = -100;
        for (int s = 0; s <= L; s++) {
            int r = tr + 1 + s;
            if (r >= BROTH_ROW) break;
            int curl = isin(s * 64 + k * 341 + (int)clk / 8) * (448 - lp / 2) / (256 * 160); // curls straighten when stretched
            int c = tc + off[k] + curl + sway * s / (256 * 14);
            int lo = pc == -100 ? c : (pc < c ? pc : c), hi = pc == -100 ? c : (pc < c ? c : pc);
            unpx(r, lo - 1); unpx(r, hi + 1);
            for (int x = lo; x <= hi; x++) px(r, x);
            pc = c;
            if (s == L && lp > 200 && (hash(clk / 50 + k * 13) & 63) < 3 + heat / 32) // drips from free ends
                for (int d = 0; d < 6; d++) if (!drips[d].on) { drips[d] = (drip_t){(int16_t)(r * 4), (int16_t)c, 1}; break; }
        }
    }
}

static void scene(const in_t *in) {
    if (in->t == 0) { lp16 = lv16 = 0; clk = 0; heat = 0; lift_t0 = 0; next_lift = 2500; memset(drips, 0, sizeof drips); }
    bool frozen = in->rest;
    if (!frozen) {
        int target = in->wpm * 256 / 80; if (target > 256) target = 256;
        heat += (target - heat) / 10 + (target > heat) - (target < heat);
        clk += 50;
        if (lift_t0 && clk - lift_t0 >= (uint32_t)lift_len) lift_t0 = 0;
        // lifts only while typing; once typing stops the sticks settle back into the bowl
        if (!lift_t0 && clk >= next_lift && in->idle < 700) {
            lift_t0 = clk;
            lift_len = 4200 - heat * 8;                            // 4.2 s calm .. ~2.2 s when typing fast
            next_lift = clk + (uint32_t)lift_len + 3500 - (uint32_t)heat * 10;
        }
        lift_step(in);
        for (int d = 0; d < 6; d++) if (drips[d].on) {
            drips[d].r += 3 + (drips[d].r / 4 > 70);
            if (drips[d].r / 4 >= BROTH_ROW - 1) drips[d].on = 0;
        }
    }
    steam();
    for (int r = ART_TOP; r < H; r++) cv[r] = (cv[r] & ~MASK[r - ART_TOP]) | ART[r - ART_TOP];
    int lp = lp16 / 16;
    int tr = BROTH_ROW + 2 - lp * 44 / 256, tc = 13 + lp * 3 / 256;
    if (lp > 8) noodles(tr, tc, lp);
    chopsticks(tr, tc);
    for (int d = 0; d < 6; d++) if (drips[d].on) px(drips[d].r / 4, drips[d].c);
}
