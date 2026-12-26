// window: rain on a window at night. Drops sit on the glass, grow as rain lands on them, then
// run down in wiggly paths, swallowing drops in their way and leaving a dotted trail. Behind the
// glass: blurry city lights (dithered bokeh) and a soft skyline with lit windows.
// Typing = harder rain (more splats, rain streaks outside). At rest everything freezes.
// Positions are in 1/16 px. Integer maths only.

#define ND 52
#define NT 160
typedef struct { int16_t y, x, vy, tx; uint8_t m, run, moved; } drop_t;
typedef struct { int16_t y, x; uint16_t life; } trail_t;
static drop_t D[ND];
static int nd;
static trail_t T[NT];
static int nt;
static uint32_t rng = 0x1234567;
static uint32_t clk; // animation frames (frozen at rest)
static int rain;     // rain intensity 0..256, eased

static uint32_t rnd(void) { rng = hash(rng + 0x9e3779b9u); return rng; }
static int rr(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }
static int isqrt_i(int v) { int r = 0, b = 1 << 14; while (b > v) b >>= 2; while (b) { if (v >= r + b) v -= r + b, r = (r >> 1) + b; else r >>= 1; b >>= 2; } return r; }
static int rad(int m) { return isqrt_i(84 * m); } // radius in 1/16 px: m=1 -> 0.5 px, m=16 -> 2 px

#define MRUN 12  // a drop this heavy starts to slide
#define MSTOP 6  // a sliding drop lighter than this sticks again

static void del_drop(int i) { D[i] = D[--nd]; }
static void add_trail(int y, int x) {
    if (nt >= NT) { T[0] = T[--nt]; }
    T[nt++] = (trail_t){(int16_t)y, (int16_t)x, (uint16_t)rr(200, 500)};
}
static int touching(const drop_t *a, const drop_t *b, int slack) {
    int dy = a->y - b->y, dx = a->x - b->x, s = rad(a->m) + rad(b->m) + slack;
    if (a->run) dy = dy > 0 ? dy : dy + rad(a->m); // running drops have a tail above the head
    return dy * dy + dx * dx < s * s;
}
static void absorb(drop_t *a, drop_t *b) { // b merges into a
    int m = a->m + b->m; if (m > 30) m = 30;
    if (!a->run) { a->y = (int16_t)((a->y * a->m + b->y * b->m) / (a->m + b->m)); a->x = (int16_t)((a->x * a->m + b->x * b->m) / (a->m + b->m)); }
    a->m = (uint8_t)m; b->m = 0;
}
static void splat(int ymin, int mmax) {
    drop_t s = {(int16_t)rr(ymin * 16, 126 * 16), (int16_t)rr(16, 30 * 16), 0, 0, (uint8_t)rr(1, mmax), 0, 0};
    for (int i = 0; i < nd; i++) if (D[i].m && touching(&D[i], &s, 6)) { absorb(&D[i], &s); return; }
    if (nd < ND) D[nd++] = s;
    else { int k = rr(0, nd - 1); if (!D[k].run) D[k] = s; }
}

static void init(void) {
    nd = nt = 0; clk = 0; rain = 0;
    for (int k = 0; k < 34; k++) splat(0, k < 14 ? 13 : 4);
    for (int k = 0; k < 18; k++) add_trail(rr(0, 120) * 16, rr(2, 29) * 16);
}

static void step(const in_t *in) {
    int target = in->wpm * 256 / 90; if (target > 256) target = 256;
    rain += (target - rain) / 12 + (target > rain) - (target < rain);
    // splats: a light drizzle, plus one per key, plus more with speed
    int p = 26 + rain / 2; // chance per frame out of 256
    if ((int)(rnd() & 255) < p) splat(0, 3 + rain / 64);
    for (int k = 0; k < in->nkeys; k++) if (rnd() & 1) splat(0, 2 + rain / 80);
    for (int i = 0; i < nd; i++) {
        drop_t *d = &D[i];
        if (!d->m) continue;
        if (!d->run) {
            if (d->m <= 3 && rnd() % 700 == 0) { d->m = 0; continue; } // tiny beads dry up
            if (d->m >= MRUN && (int)(rnd() & 255) < 20 + d->m) { d->run = 1; d->vy = 0; d->tx = d->x; d->moved = 0; }
            continue;
        }
        int vmax = 3 + d->m / 3 + rain / 48;         // heavier and wetter = faster
        if (rnd() % 40 == 0) d->vy = 0; /* stick-slip */ else d->vy += 1; if (d->vy > vmax) d->vy = (int16_t)vmax;
        int oy = d->y; d->y += d->vy;
        d->moved += (uint8_t)(d->y / 16 - oy / 16);
        if (d->y / 48 != oy / 48) { // every 3 px pick a new sideways nudge
            d->tx = (int16_t)(d->x + rr(-14, 14));
            if (d->tx < 24) d->tx = 24;
            if (d->tx > 29 * 16) d->tx = 29 * 16;
        }
        d->x += (d->tx - d->x) / 5;
        if (d->moved >= 2) { // drop a bead of water behind every couple of px
            d->moved = 0;
            if (rnd() % 2 == 0) add_trail(d->y - rad(d->m) - 8, d->x + rr(-3, 3));
            if (rnd() % 4 == 0 && d->m > 1) d->m--;
        }
        for (int j = 0; j < nd; j++) if (j != i && D[j].m && touching(d, &D[j], 0)) absorb(d, &D[j]);
        for (int k = 0; k < nt; k++) { // swallow trail beads in the way
            int dy = T[k].y - d->y, dx = T[k].x - d->x, R = rad(d->m) + 4;
            if (dy < R && dy > -2 * R && dx * dx < R * R) { T[k] = T[--nt]; k--; }
        }
        if (d->m < MSTOP && d->vy >= 4) { d->run = 0; d->vy = 0; }
        if (d->y > (H + 6) * 16) d->m = 0;
    }
    for (int i = 0; i < nd; i++) if (!D[i].m) { del_drop(i); i--; }
    for (int k = 0; k < nt; k++) if (--T[k].life == 0) { T[k] = T[--nt]; k--; }
}

// ---- background: city glow, skyline, bokeh lights, rain streaks outside ----
typedef struct { int8_t c0, c1; uint8_t top; } bld_t;
static const bld_t B[] = {{0, 5, 104}, {6, 10, 96}, {11, 13, 108}, {14, 19, 92}, {20, 22, 102}, {23, 27, 97}, {28, 31, 106}};
typedef struct { uint8_t r, c, R, lv; } bokeh_t;
static const bokeh_t K[] = {{13, 9, 6, 3}, {36, 23, 6, 2}, {56, 8, 4, 3}, {22, 26, 3, 4}, {48, 17, 2, 5}};

static void background(void) {
    int sky[W]; // skyline height per column; the sky glows just above the roofs
    for (unsigned b = 0; b < sizeof B / sizeof B[0]; b++) for (int c = B[b].c0; c <= B[b].c1; c++) sky[c] = B[b].top;
    sky[16] = sky[17] = 84; // a spire on the tall tower
    for (int c = 0; c < W; c++) for (int r = sky[c] - 22; r < sky[c]; r++) {
        int lv = 8 - (sky[c] - r) / 3;
        if (lv > 0 && bayer(c, r) < lv) px(r, c);
    }
    for (unsigned b = 0; b < sizeof B / sizeof B[0]; b++) {
        for (int r = B[b].top; r < H; r++) for (int c = B[b].c0; c <= B[b].c1; c++) unpx(r, c);
        for (int r = B[b].top + 3; r < H - 1; r += 4)
            for (int c = B[b].c0 + 1; c < B[b].c1; c += 2) {
                uint32_t h = hash(b * 977 + r * 31 + c);
                int on = h % 5 == 0;
                if (h % 17 == 0) on = (clk / 80 + h / 17) % 3 != 0; // a few lights switch now and then
                if (on) px(r, c);
            }
    }
    for (unsigned k = 0; k < sizeof K / sizeof K[0]; k++) {
        int R = K[k].R, lv = K[k].lv + (isin((int)(clk * 3 + k * 137)) > 160); // slow shimmer
        for (int dr = -R; dr <= R; dr++) for (int dc = -R; dc <= R; dc++) {
            int d2 = dr * dr + dc * dc, r = K[k].r + dr, c = K[k].c + dc;
            if (d2 > R * R + R / 2) continue;
            int l = d2 > (R - 1) * (R - 1) ? lv + 4 : lv + 2; // brighter rim like real bokeh
            if (bayer(c, r) < l) px(r, c);
        }
    }
    if (rain > 40) { // rain streaks outside, slanted, more with harder rain
        int n = rain / 32;
        for (int s = 0; s < n; s++) {
            uint32_t ph = clk * 7 + hash(s * 7919) % 160, cyc = ph / 160, y = ph % 160;
            int c = (int)(hash(s * 31 + cyc * 101) % 34) - 1;
            for (int k = 0; k < 6; k += 2) px((int)y - 16 + k, c + (int)(y + k) / 24);
        }
    }
}

static int in_drop(int dy, int dx, int R, int tail) { // round head + (if sliding) a cone narrowing upward
    if (dy * dy + dx * dx < R * R) return 1;
    if (tail && dy < 0 && dy > -tail) { int w = R * (tail + dy) / tail; return dx * dx < w * w; }
    return 0;
}
static void draw_drop(const drop_t *d, int pass) {
    int R = rad(d->m), cy = d->y, cx = d->x;
    if (R < 13) R = 12;                       // tiny drops: one pixel
    int tail = d->run ? R * 5 / 2 : 0;
    int Rp = pass ? R : R + 14, tp = tail ? tail + 14 : 0;
    for (int r = (cy - Rp - tp) / 16 - 1; r <= (cy + Rp) / 16 + 1; r++)
        for (int c = (cx - Rp) / 16 - 1; c <= (cx + Rp) / 16 + 1; c++)
            if (in_drop(r * 16 + 8 - cy, c * 16 + 8 - cx, Rp, tp)) { if (pass) px(r, c); else unpx(r, c); }
    if (pass && R >= 22) unpx((cy - R / 2) / 16, (cx - R / 3) / 16); // glint
}

static void scene(const in_t *in) {
    if (in->t == 0) init();
    if (!in->rest) { step(in); clk++; }
    background();
    for (int i = 0; i < nd; i++) draw_drop(&D[i], 0);
    for (int k = 0; k < nt; k++) { int r = T[k].y / 16, c = T[k].x / 16; unpx(r - 1, c); unpx(r + 1, c); px(r, c); }
    for (int i = 0; i < nd; i++) draw_drop(&D[i], 1);
}
