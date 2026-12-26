// Idle animations for the main layer's number and title (see layer_anim.h).
// Everything is integer math: angles are 1024 per turn, most values Q12 (4096 = 1.0),
// positions Q4 (16 = one pixel). Drawn on an upright canvas (32 wide x 128 tall).
#include "layer_anim.h"
#include <string.h>

#define R0 38 // the number: rows R0..R1 (seated view)
#define R1 65
#define NR (R1 - R0 + 1)
#define T0 74 // the title: rows T0..T1
#define T1 80
#define NT (T1 - T0 + 1)
#define ONE 4096

static uint32_t digit[5][NR];   // each layer's number, bit c = column c
static uint32_t title[5][NT];   // each layer's title
static int      C0, C1;         // columns of the main layer's number
typedef struct {
    uint8_t layer, c0, c1;
} letter_t;
static letter_t main_letters[8], spare[24]; // MAIN's letters, and the other layers' (for the flap board)
static uint8_t  n_main, n_spare;
static uint32_t cv[128];
static bool     ready = false;

// ---------------------------------------------------------------- math

static const int16_t sinq[257] = {
    0, 25, 50, 75, 101, 126, 151, 176, 201, 226, 251, 276, 301, 326, 351, 376,
    401, 426, 451, 476, 501, 526, 551, 576, 601, 626, 651, 675, 700, 725, 750, 774,
    799, 824, 848, 873, 897, 922, 946, 971, 995, 1020, 1044, 1068, 1092, 1117, 1141, 1165,
    1189, 1213, 1237, 1261, 1285, 1309, 1332, 1356, 1380, 1404, 1427, 1451, 1474, 1498, 1521, 1544,
    1567, 1591, 1614, 1637, 1660, 1683, 1706, 1729, 1751, 1774, 1797, 1819, 1842, 1864, 1886, 1909,
    1931, 1953, 1975, 1997, 2019, 2041, 2062, 2084, 2106, 2127, 2149, 2170, 2191, 2213, 2234, 2255,
    2276, 2296, 2317, 2338, 2359, 2379, 2399, 2420, 2440, 2460, 2480, 2500, 2520, 2540, 2559, 2579,
    2598, 2618, 2637, 2656, 2675, 2694, 2713, 2732, 2751, 2769, 2788, 2806, 2824, 2843, 2861, 2878,
    2896, 2914, 2932, 2949, 2967, 2984, 3001, 3018, 3035, 3052, 3068, 3085, 3102, 3118, 3134, 3150,
    3166, 3182, 3198, 3214, 3229, 3244, 3260, 3275, 3290, 3305, 3320, 3334, 3349, 3363, 3378, 3392,
    3406, 3420, 3433, 3447, 3461, 3474, 3487, 3500, 3513, 3526, 3539, 3551, 3564, 3576, 3588, 3600,
    3612, 3624, 3636, 3647, 3659, 3670, 3681, 3692, 3703, 3713, 3724, 3734, 3745, 3755, 3765, 3775,
    3784, 3794, 3803, 3812, 3822, 3831, 3839, 3848, 3857, 3865, 3873, 3881, 3889, 3897, 3905, 3912,
    3920, 3927, 3934, 3941, 3948, 3954, 3961, 3967, 3973, 3979, 3985, 3991, 3996, 4002, 4007, 4012,
    4017, 4022, 4027, 4031, 4036, 4040, 4044, 4048, 4052, 4055, 4059, 4062, 4065, 4068, 4071, 4074,
    4076, 4079, 4081, 4083, 4085, 4087, 4088, 4090, 4091, 4092, 4093, 4094, 4095, 4095, 4096, 4096,
    4096
};

static int isin(int a) { // a: 1024 per turn -> Q12
    a &= 1023;
    int q = a >> 8, i = a & 255;
    int v = (q & 1) ? sinq[256 - i] : sinq[i];
    return (q & 2) ? -v : v;
}
static int icos(int a) { return isin(a + 256); }

static int clampq(int t) { return t < 0 ? 0 : t > ONE ? ONE : t; }
static int ease(int t) { // smoothstep, Q12
    int64_t x = clampq(t);
    return (int)(x * x * (3 * ONE - 2 * x) >> 24);
}
static int prog(int u, int start, int len) { return clampq((int)((int64_t)(u - start) * ONE / len)); } // 0..1 over [start, start+len)
static int round12(int v) { return (v + 2048) >> 12; }

static uint32_t hash(uint32_t x) {
    x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16;
    return x;
}

// ---------------------------------------------------------------- canvas

static void set(int c, int r) {
    if (r >= 0 && r < 128 && c >= 0 && c < 32) cv[r] |= 1u << c;
}
static bool one_px(int r, int c) { return r >= R0 && r <= R1 && c >= 0 && c < 32 && (digit[0][r - R0] >> c & 1); }
static uint32_t span(int c0, int c1) { // columns c0..c1; anything off the screen is left out
    if (c0 < 0) c0 = 0;
    if (c1 > 31) c1 = 31;
    if (c1 < c0) return 0;
    return (c1 >= 31 ? 0xFFFFFFFFu : (1u << (c1 + 1)) - 1) & ~((1u << c0) - 1);
}

static bool img_px(const char *img, int r, int c) { // left screen: seated (r, c) = panel (127 - r, c)
    return ((const uint8_t *)img)[(c >> 3) * 128 + 127 - r] >> (c & 7) & 1;
}
static void panel_or(uint8_t *buf, int r, uint32_t bits) {
    for (int c = 0; c < 32; c++)
        if (bits >> c & 1) buf[(c >> 3) * 128 + 127 - r] |= (uint8_t)(1 << (c & 7));
}
static void panel_clear(uint8_t *buf, int r, uint32_t bits) {
    for (int c = 0; c < 32; c++)
        if (bits >> c & 1) buf[(c >> 3) * 128 + 127 - r] &= (uint8_t)~(1 << (c & 7));
}

// Draws the main number moved/scaled/rotated: pivot (pr, pc) lands at (out_r, out_c), all Q4.
static void transform(int pr, int pc, int out_r, int out_c, int sx, int sy, int angle) {
    int cs = icos(angle), sn = isin(angle);
    int ix = (int)(((int64_t)ONE << 12) / sx), iy = (int)(((int64_t)ONE << 12) / sy);
    for (int r = 4; r < 96; r++)
        for (int c = 0; c < 32; c++) {
            int oy = r * 16 + 8 - out_r, ox = c * 16 + 8 - out_c;
            int ry = (oy * cs + ox * sn) >> 12, rx = (-oy * sn + ox * cs) >> 12; // undo the rotation
            int sr = pr + (ry * iy >> 12), sc = pc + (rx * ix >> 12);           // undo the scale
            if (one_px(sr >> 4, sc >> 4)) set(c, r);
        }
}

// ---------------------------------------------------------------- number animations

// 3D tumble: floats up and turns around all three axes as a 4-pixel-thick slab. Faces
// turned toward you are solid, faces at an angle are dithered.
static int16_t zb[128][32];
static uint8_t lt[128][32];
static const uint8_t bayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

typedef struct {
    int cy, sy, cp, sp, cr, sr;
} rot_t;
static void rot(const rot_t *m, int *x, int *y, int *z) {
    int X = *x, Y = *y, Z = *z, t;
    t = (X * m->cy + Z * m->sy) >> 12, Z = (-X * m->sy + Z * m->cy) >> 12, X = t; // around vertical
    t = (Y * m->cp - Z * m->sp) >> 12, Z = (Y * m->sp + Z * m->cp) >> 12, Y = t;  // around horizontal
    t = (X * m->cr - Y * m->sr) >> 12, Y = (X * m->sr + Y * m->cr) >> 12, X = t;  // in the screen plane
    *x = X, *y = Y, *z = Z;
}
static void plot3d(const rot_t *m, int x, int y, int z, int nx, int ny, int nz, int lift) {
    rot(m, &x, &y, &z);
    int r = ((R0 + R1 + 1) * 8 + y - lift) >> 4, c = ((C0 + C1 + 1) * 8 + x) >> 4;
    if (r < 0 || r >= 128 || c < 0 || c >= 32 || z >= zb[r][c]) return;
    rot(m, &nx, &ny, &nz);
    zb[r][c] = (int16_t)z;
    int L    = (nz < 0 ? -nz : nz) >> 4;              // how squarely it faces you
    lt[r][c] = (uint8_t)(L > 255 ? 255 : L);
}

static void anim_tumble(int u) {
    int    e = ease(u);
    rot_t  m;
    int    yaw = ease(prog(u, 0, 3686)) >> 2, pitch = ease(prog(u, 328, 3277)) >> 2;
    int    roll = (147 * isin(e >> 2) >> 12) * (ONE - u) >> 12;
    int    lift = (14 * 16 * isin(e >> 3) >> 12) + ((24 * isin(u * 3 >> 2) >> 12) * isin(u >> 3) >> 12);
    m.cy = icos(yaw), m.sy = isin(yaw), m.cp = icos(pitch), m.sp = isin(pitch), m.cr = icos(roll), m.sr = isin(roll);
    for (int r = 0; r < 128; r++)
        for (int c = 0; c < 32; c++) zb[r][c] = INT16_MAX;
    for (int r2 = R0 * 2; r2 < (R1 + 1) * 2; r2++)
        for (int c2 = C0 * 2; c2 < (C1 + 1) * 2; c2++) {
            int r = r2 >> 1, c = c2 >> 1;
            if (!one_px(r, c)) continue;
            int x = c2 * 8 + 4 - (C0 + C1 + 1) * 8, y = r2 * 8 + 4 - (R0 + R1 + 1) * 8;
            plot3d(&m, x, y, -32, 0, 0, -ONE, lift); // front and back faces
            plot3d(&m, x, y, 32, 0, 0, ONE, lift);
            int nx = !one_px(r, (c2 + 1) >> 1) - !one_px(r, (c2 - 1) >> 1);
            int ny = !one_px((r2 + 1) >> 1, c) - !one_px((r2 - 1) >> 1, c);
            if (!nx && !ny) continue;
            int n = nx && ny ? 2896 : ONE; // edge of the glyph: the side wall, normal pointing out
            for (int k = 1; k < 8; k++) plot3d(&m, x, y, -32 + k * 8, nx * n, ny * n, 0, lift);
        }
    for (int r = 0; r < 128; r++)
        for (int c = 0; c < 32; c++) {
            if (zb[r][c] == INT16_MAX) continue;
            int L = lt[r][c], level = L > 192 ? 16 : L > 115 ? 9 : L > 51 ? 5 : 2;
            if (bayer4[r & 3][c & 3] < level) set(c, r);
        }
}

// Odometer: rolls through the other layers' numbers like a reel and lands back on 1.
#define PITCH 34
static int back_out(int u) { // decelerate, overshoot a little, settle (Q12)
    int64_t v = clampq(u) - ONE;
    return ONE + (int)(((v * v) >> 12) * (((9830 * v) >> 12) + 5734) >> 12);
}
static void anim_odometer(int u) {
    int pos   = back_out(u) * 5 * PITCH * 16 >> 12;
    int speed = (back_out(u + 82) - back_out(u)) * 5 * PITCH >> 12;
    if (speed < 0) speed = -speed;
    for (int i = 0; i < 6; i++) {
        const uint32_t *g   = digit[i % 5];
        int             off = i * PITCH * 16 - pos;
        for (int k = 0; k < NR; k++) {
            int r = (R0 + k) * 16 + off + 8;
            if (r < 0) continue;
            r >>= 4;
            if (r >= R0 - 2 && r <= R1 + 2) cv[r] |= g[k];
            if (speed > 3) // motion streaks while it's spinning fast
                for (int s = 1; s < speed / 2 && s < 5; s++)
                    if ((R0 + k + s) % 2 == 0 && r + s >= R0 - 2 && r + s <= R1 + 2) cv[r + s] |= g[k];
        }
    }
}

// Jump + flip: crouches, leaps with a front flip, lands with a squash and wobbles.
static void anim_jump(int u) {
    int sx = ONE, sy = ONE, h = 0, angle = 0;
    if (u < 614) { // crouch
        int e = ease(prog(u, 0, 614));
        sy = ONE - (1229 * e >> 12), sx = ONE + (819 * e >> 12);
    } else if (u < 2458) { // up 22 rows with a full flip
        int v = prog(u, 614, 1844), s = isin(v >> 3);
        h = 22 * 16 * s >> 12, sy = ONE + (614 * (ONE - s) >> 12), sx = (int)(((int64_t)ONE << 12) / sy);
        angle = ease(v) >> 2;
    } else if (u < 2949) { // land: squash
        int e = ONE - ease(prog(u, 2458, 491));
        sy = ONE - (1434 * e >> 12), sx = ONE + (1229 * e >> 12);
    } else { // wobble out
        int v = prog(u, 2949, 1147), w = (492 * isin(v * 3 >> 3) >> 12) * (ONE - v) >> 12;
        sy = ONE + w, sx = ONE - w;
    }
    int pc = (C0 + C1 + 1) * 8;
    if (angle) {
        int mid = (R1 + 1) * 16 - h - (R1 + 1 - R0) * 8 * sy / ONE;
        transform((R0 + R1 + 1) * 8, pc, mid, pc, sx, sy, angle);
    } else {
        transform((R1 + 1) * 16, pc, (R1 + 1) * 16 - h, pc, sx, sy, 0);
    }
}

// Tile wave: 4x4 tiles flip over in a diagonal wave, popping up as they turn.
static void anim_tiles(int u) {
    int rows = NR / 4, cols = (C1 - C0 + 1) / 4;
    for (int tr = 0; tr < rows; tr++)
        for (int tc = 0; tc < cols; tc++) {
            int p = ease(prog(u, (tr + tc) * 2253 / (rows + cols - 2), 1638));
            int cs = icos(p >> 2), lift = round12(2 * isin(p >> 3));
            int r0 = R0 + tr * 4, c0 = C0 + tc * 4, mid2 = 2 * c0 + 3;
            for (int r = r0; r < r0 + 4; r++)
                for (int c = c0; c < c0 + 4; c++) {
                    if (!one_px(r, c) || (cs < 0 && ((r + c) & 1))) continue; // back of the tile: dotted
                    set((((mid2 << 12) + (2 * c - mid2) * cs + ONE) >> 13), r - lift);
                }
        }
}

// 3D printer: a scan wipes the number away, then a print head on a rail rebuilds it.
static void anim_printer(int u) {
    int rail = R0 - 6;
    if (u < 492) { // scan line sweeps down, erasing
        int scan = R0 + (NR * ease(prog(u, 0, 492)) >> 12);
        for (int r = scan + 1; r <= R1; r++) cv[r] |= digit[0][r - R0];
        cv[scan] |= span(C0 - 2, C1 + 2);
        return;
    }
    if (u > 3850) { // done: the head has parked
        for (int r = R0; r <= R1; r++) cv[r] |= digit[0][r - R0];
        cv[rail] |= span(C0 - 3, C1 + 3) & 0x55555555u;
        return;
    }
    int p = (int)((int64_t)(u - 492) * NR * ONE / 3359), k = p >> 12, frac = p & 4095;
    if (k > NR - 1) k = NR - 1, frac = 4095;
    for (int r = R1 - k + 1; r <= R1; r++) cv[r] |= digit[0][r - R0]; // rows already printed
    int r = R1 - k, len = C1 - C0 + 1, n = (frac * len >> 12) + 1;
    int hc = k % 2 == 0 ? C0 + n - 1 : C1 - n + 1; // back and forth
    cv[r] |= digit[0][r - R0] & (k % 2 == 0 ? span(C0, hc) : span(hc, C1));
    set(hc, r - 1);
    cv[r - 2] |= span(hc - 1, hc + 1), cv[r - 3] |= span(hc - 1, hc + 1); // nozzle
    for (int rr = rail + 1; rr < r - 3; rr++) set(hc, rr);              // arm
    cv[rail] |= span(C0 - 3, C1 + 3);                                   // rail
}

// Rotate 360: spins flat once around.
static void anim_rotate(int u) {
    int pr = (R0 + R1 + 1) * 8, pc = (C0 + C1 + 1) * 8;
    transform(pr, pc, pr, pc, ONE, ONE, ease(u) >> 2);
}

// ---------------------------------------------------------------- title animations

static uint32_t letter_row(const letter_t *l, int k) { return title[l->layer][k] & span(l->c0, l->c1); }
static void     put_row(int r, uint32_t bits) {
    if (r >= 0 && r < 128) cv[r] |= bits;
}

static void anim_wave(int u) { // letters hop one after another
    for (int i = 0; i < n_main; i++) {
        int dy = round12(7 * isin(prog(u, i * 573, 1843) >> 3));
        for (int k = 0; k < NT; k++) put_row(T0 + k - dy, letter_row(&main_letters[i], k));
    }
}

static void anim_retype(int u) { // deleted right to left with a block cursor, typed back in
    int n = n_main, shown;
    if (u < 1638) shown = n - u * (n + 1) / 1638;
    else if (u < 2253) shown = 0;
    else shown = (u - 2253) * (n + 1) / 1638;
    if (shown > n) shown = n;
    if (shown < 0) shown = 0;
    for (int i = 0; i < shown; i++)
        for (int k = 0; k < NT; k++) put_row(T0 + k, letter_row(&main_letters[i], k));
    if (u < 3973 && (u * 40 >> 12) % 4 < 3) { // blinking cursor
        int c = shown ? main_letters[shown - 1].c1 + 2 : main_letters[0].c0;
        if (c <= 31) // past the right edge once the word is complete: off screen
            for (int r = T0; r <= T1; r++) cv[r] |= span(c, c + 3 > 31 ? 31 : c + 3);
    }
}

static void anim_flap(int u) { // each letter clatters through other letters like a departure board
    for (int i = 0; i < n_main; i++) {
        const letter_t *l = &main_letters[i];
        int             p = (int)((int64_t)(u - i * 328) * ONE / 2458);
        if (p <= 0 || p >= ONE || !n_spare) {
            for (int k = 0; k < NT; k++) put_row(T0 + k, letter_row(l, k));
            continue;
        }
        int             k9 = p * 9 >> 12, sub = (p * 9) & 4095;
        const letter_t *s  = &spare[(k9 * 7 + i * 3) % n_spare];
        int             d  = (l->c0 + l->c1 - s->c0 - s->c1) / 2; // centre it on this letter
        for (int k = 0; k < NT; k++) {
            if (sub < 1434 && k < 3) continue; // the flap is falling: bottom half only
            uint32_t b = letter_row(s, k);
            put_row(T0 + k, d >= 0 ? b << d : b >> -d);
        }
        if (sub < 1434) cv[T0 + 3] |= span(l->c0, l->c1); // hinge
    }
}

static void anim_flip(int u) { // each letter turns over in sequence, dotted on its back
    for (int i = 0; i < n_main; i++) {
        const letter_t *l    = &main_letters[i];
        int             cs   = icos(ease(prog(u, i * 614, 1843)) >> 2);
        int             mid2 = l->c0 + l->c1;
        for (int k = 0; k < NT; k++) {
            uint32_t b = letter_row(l, k);
            for (int c = l->c0; c <= l->c1; c++)
                if ((b >> c & 1) && !(cs < 0 && ((T0 + k + c) & 1))) set(((mid2 << 12) + (2 * c - mid2) * cs + ONE) >> 13, T0 + k);
        }
    }
}

// ---------------------------------------------------------------- more (added 2026-12-08)

static int pcol(void) { return (C0 + C1 + 1) * 8; }      // number's centre column, Q4
static int prow(void) { return (R0 + R1 + 1) * 8; }      // and row
static bool edge_px(int r, int c) { return one_px(r, c) && (!one_px(r - 1, c) || !one_px(r + 1, c) || !one_px(r, c - 1) || !one_px(r, c + 1)); }

// liquid. Drains out of the outline, then fills back up with a sloshing surface.
static void anim_liquid(int u) {
    int lv = u < 1638 ? ONE - ease(prog(u, 0, 1638)) : u < 2048 ? 0 : ease(prog(u, 2048, 2048));
    int top = (R1 + 1) * 16 - lv * (NR + 3) * 16 / ONE;
    for (int r = R0; r <= R1; r++)
        for (int c = C0; c <= C1; c++) {
            if (!one_px(r, c)) continue;
            int surf = top + (24 * isin(c * 90 + u * 3 / 4) >> 12); // +-1.5 px waves
            if (edge_px(r, c) || r * 16 + 8 >= surf) set(c, r);
        }
}

// long shadow. A dotted shadow swings once around it, like the sun going round.
static void anim_shadow(int u) {
    int a = (ease(u) >> 2) + 128, len = 7 * 16 * isin(u >> 3) >> 12; // up to 7 px, in and out
    int dx = icos(a) * len >> 12, dy = isin(a) * len >> 12, steps = len / 16 + 1;
    for (int r = R0 - 6; r <= R1 + 6; r++)
        for (int c = 0; c < 32; c++) {
            if (one_px(r, c)) {
                set(c, r);
                continue;
            }
            if ((r + c) & 1) continue;
            for (int s = 1; s <= steps; s++)
                if (one_px((r * 16 - dy * s / steps + 8) >> 4, (c * 16 - dx * s / steps + 8) >> 4)) {
                    set(c, r);
                    break;
                }
        }
}

// old TV. Collapses to a line, then a dot that fades; blinks back on with a bounce.
static void anim_tv(int u) {
    int pr = prow(), pc = pcol(), w = (C1 - C0 + 1) * 5 / 4;
    if (u < 1024) {
        int e = ease(prog(u, 0, 1024));
        transform(pr, pc, pr, pc, ONE + (1024 * e >> 12), ONE - ((ONE - 300) * e >> 12), 0);
    } else if (u < 1536) {
        int half = w * (ONE - ease(prog(u, 1024, 512))) >> 13;
        cv[pr >> 4] |= span((pc >> 4) - half, (pc >> 4) + half);
    } else if (u < 1900) {
        set(pc >> 4, pr >> 4), set((pc >> 4) - 1, pr >> 4), set(pc >> 4, (pr >> 4) - 1), set((pc >> 4) - 1, (pr >> 4) - 1);
    } else if (u < 2560) {
        return; // dark
    } else if (u < 3072) {
        int half = w * ease(prog(u, 2560, 512)) >> 13;
        cv[pr >> 4] |= span((pc >> 4) - half, (pc >> 4) + half);
    } else {
        int b = back_out(prog(u, 3072, 1024));
        transform(pr, pc, pr, pc, ONE + (1024 * (ONE - b) >> 12), 300 + ((ONE - 300) * b >> 12), 0);
    }
}

// pendulum. A string drops from above; it swings, settles, the string goes back up.
static void anim_pendulum(int u) {
    int pr = (R0 - 8) * 16, pc = pcol();
    int env   = (ONE - u) * (u < 600 ? u * ONE / 600 : ONE) >> 12;
    int angle = (64 * isin(u * 5 / 8) >> 12) * env >> 12; // up to ~0.4 rad, 2.5 swings, dying away
    transform(pr, pc, pr, pc, ONE, ONE, angle);
    int str = u < 400 ? u * ONE / 400 : u > 3696 ? (ONE - u) * ONE / 400 : ONE; // string length shown
    int dy  = (R0 - (pr >> 4)) * 16 * str >> 12, cs = icos(angle), sn = isin(angle);
    for (int s = 0; s <= dy; s += 32) set((pc + (s * sn >> 12)) >> 4, (pr + (s * cs >> 12)) >> 4);
    if (str) set((pc >> 4) - 1, pr >> 4), set(pc >> 4, pr >> 4), set((pc >> 4) + 1, pr >> 4); // the pin
}

// shredder. Two-row strips slide out sideways, alternating, then file back in.
static void anim_shred(int u) {
    for (int r = R0; r <= R1; r++) {
        int k = (r - R0) / 2, dir = k % 2 ? 1 : -1, n = NR / 2;
        int out = ease(prog(u, k * 50, 1200)) - ease(prog(u, 2200 + (n - k) * 50, 1200));
        int off = dir * 7 * out >> 12;
        uint32_t b = digit[0][r - R0];
        cv[r] |= off >= 0 ? b << off : b >> -off;
    }
}

// melt. Each column sags into a drip and falls off the bottom of the screen; then
// it drips back down from the top, the tail catching up as it settles into place.
static void anim_melt(int u) {
    for (int c = C0; c <= C1; c++) {
        int d, y;   // stretch and drop, in rows
        bool up;    // stretching up (coming back in) instead of down
        if (u < 2048) { // melting off: sag first, then fall faster and faster
            int lag = 300 + (200 * isin(c * 70) >> 12);                // neighbours move together: it sags as one
            int t = prog(u, lag, 1500), g = t > 1434 ? t - 1434 : 0;
            int drip = 4 + (int)(hash((uint32_t)c * 7 + 3) % 10);    // some columns drip further than others
            d = drip * (t < 2048 ? t * ONE / 2048 : ONE) >> 12, y = (int)((int64_t)g * g * 230 >> 24), up = false;
        } else { // dripping back in from the top: fast, slowing as it lands; the tail shrinks
            int t = prog(u, 2048 + 250 + (200 * isin(c * 70 + 512) >> 12), 1500), o = ONE - t;
            d = (4 + (int)(hash((uint32_t)c * 13 + 5) % 10)) * o >> 12, y = -((R1 + 16) * (int)((int64_t)o * o >> 12) >> 12), up = true;
        }
        for (int rd = R0 - (up ? d : 0); rd <= R1 + (up ? 0 : d); rd++) {
            int r = up ? R1 - (R1 - rd) * NR / (NR + d) : R0 + (rd - R0) * NR / (NR + d);
            if (one_px(r, c)) set(c, rd + y);
        }
    }
}

// Title, drop. Letters drop out of sight one by one, then fall back in and bounce.
static void anim_drop(int u) {
    for (int i = 0; i < n_main; i++) {
        int dy;
        if (u < 2048) dy = 9 * ease(prog(u, i * 300, 700)) >> 12;
        else dy = -9 + (9 * back_out(prog(u, 2048 + i * 300, 900)) >> 12);
        for (int k = 0; k < NT; k++) {
            int r = T0 + k + dy;
            if (r >= T0 && r <= T1) put_row(r, letter_row(&main_letters[i], k)); // only seen through the title's slot
        }
    }
}

// Title, shuffle. Outer letters swap over the top, inner ones under; a beat, then back.
static void anim_shuffle(int u) {
    int e = u < 1638 ? ease(prog(u, 0, 1638)) : u < 2458 ? ONE : ONE - ease(prog(u, 2458, 1638));
    int n = n_main;
    for (int i = 0; i < n; i++) {
        const letter_t *l = &main_letters[i], *t = &main_letters[n - 1 - i];
        int dc = ((t->c0 + t->c1) - (l->c0 + l->c1)) / 2 * e >> 12;
        int up = (i == 0 || i == n - 1 ? -4 : 3) * isin(e >> 3) >> 12; // arcs: outer over, inner under
        for (int k = 0; k < NT; k++) {
            uint32_t b = letter_row(l, k);
            put_row(T0 + k + up, dc >= 0 ? b << dc : b >> -dc);
        }
    }
}

// Title, marquee. Scrolls off to the left and comes round again from the right.
static void anim_marquee(int u) {
    int off = (32 * ease(u) >> 12) & 31; // all the way round = back where it started
    for (int k = 0; k < NT; k++) {
        uint32_t b = title[0][k];
        put_row(T0 + k, (b >> off) | (off ? b << (32 - off) : 0));
    }
}

// Title, highlight. A bar of inverse video sweeps across it, there and back.
static void anim_highlight(int u) {
    int x = -7 + (46 * ease(u < 2048 ? prog(u, 0, 2048) : ONE - prog(u, 2048, 2048)) >> 12);
    uint32_t bar = span(x, x + 5);
    for (int r = T0 - 1; r <= T1 + 1; r++) put_row(r, ((r >= T0 && r <= T1 ? title[0][r - T0] : 0) ^ bar));
}

// ---------------------------------------------------------------- the schedule

typedef struct {
    void (*fn)(int);
    uint16_t ms;
} anim_t;
static const anim_t anims[] = {
    {anim_tumble, 3200}, {anim_odometer, 2000}, {anim_jump, 2200}, {anim_tiles, 2000}, {anim_printer, 3600}, {anim_rotate, 1800}, // number
    {anim_liquid, 3000}, {anim_shadow, 2600},   {anim_tv, 2400},   {anim_pendulum, 3200}, {anim_shred, 2200}, {anim_melt, 3600},
    {anim_wave, 1700},   {anim_retype, 2500},   {anim_flap, 2000}, {anim_flip, 1800},                                         // title
    {anim_drop, 2400},   {anim_shuffle, 2400},  {anim_marquee, 1800}, {anim_highlight, 1600},
};
#define N_NUMBER 12
#define N_TITLE 8

static void letters_of(int layer, letter_t *out, uint8_t *n, uint8_t max) {
    uint32_t cols = 0;
    for (int k = 0; k < NT; k++) cols |= title[layer][k];
    for (int c = 0; c < 32 && *n < max;) {
        if (!(cols >> c & 1)) {
            c++;
            continue;
        }
        int c0 = c;
        while (c < 32 && (cols >> c & 1)) c++;
        out[(*n)++] = (letter_t){(uint8_t)layer, (uint8_t)c0, (uint8_t)(c - 1)};
    }
}

void lanim_init(const char *const imgs[5]) {
    for (int l = 0; l < 5; l++) {
        for (int k = 0; k < NR; k++)
            for (int c = 8; c < 31; c++)
                if (img_px(imgs[l], R0 + k, c)) digit[l][k] |= 1u << c;
        for (int k = 0; k < NT; k++)
            for (int c = 0; c < 32; c++)
                if (img_px(imgs[l], T0 + k, c)) title[l][k] |= 1u << c;
    }
    uint32_t cols = 0;
    for (int k = 0; k < NR; k++) cols |= digit[0][k];
    for (C0 = 0; C0 < 31 && !(cols >> C0 & 1); C0++) {}
    for (C1 = 31; C1 > C0 && !(cols >> C1 & 1); C1--) {}
    letters_of(0, main_letters, &n_main, 8);
    for (int l = 1; l < 5; l++) letters_of(l, spare, &n_spare, 24);
    ready = true;
}

static void draw_anim(uint8_t *buf, int n, int u) { // swap the static part for animation n's frame
    memset(cv, 0, sizeof(cv));
    anims[n].fn(u);
    if (n < N_NUMBER) {
        for (int k = 0; k < NR; k++) panel_clear(buf, R0 + k, digit[0][k]);
    } else {
        for (int k = 0; k < NT; k++) panel_clear(buf, T0 + k, title[0][k]);
    }
    for (int r = 0; r < 128; r++)
        if (cv[r]) panel_or(buf, r, cv[r]);
}

void lanim_play(uint8_t *buf, int n, int u) {
    if (ready && n >= 0 && n < N_NUMBER + N_TITLE) draw_anim(buf, n, clampq(u));
}

bool lanim_draw(uint8_t *buf, uint8_t layer, uint32_t idle_ms, uint32_t now) {
    static uint32_t seed = 1;
    if (!ready || layer != 0 || idle_ms < LANIM_START_MS) {
        seed = hash(now) | 1; // a fresh mix of animations next time
        return false;
    }
    if (idle_ms >= LANIM_STOP_MS) return false;
    // A number animation, then a title one straight after it, then the next number
    // LANIM_SLOT_MS after the title started; each picked at random.
    // Never the same one twice in a row: pick from the others, skipping the last one.
    uint32_t start = LANIM_START_MS;
    int      last_n = -1, last_t = -1;
    for (uint32_t k = 0;; k++) {
        int nn = (int)(hash(seed + 2 * k) % (last_n < 0 ? N_NUMBER : N_NUMBER - 1));
        int nt = (int)(hash(seed + 2 * k + 1) % (last_t < 0 ? N_TITLE : N_TITLE - 1));
        if (last_n >= 0 && nn >= last_n) nn++;
        if (last_t >= 0 && nt >= last_t) nt++;
        last_n = nn, last_t = nt, nt += N_NUMBER;
        uint32_t title = start + anims[nn].ms, next = title + LANIM_SLOT_MS;
        if (idle_ms < next) {
            int n = idle_ms < title ? nn : nt;
            uint32_t s = idle_ms < title ? start : title, in = idle_ms - s;
            if (in >= anims[n].ms || s + anims[n].ms > LANIM_STOP_MS) return false;
            draw_anim(buf, n, (int)(in * ONE / anims[n].ms));
            return true;
        }
        start = next;
    }
}
