// Two screens with a giant VI, 64x128: VI sunset, and VI outline (at the end).
// VI sunset: a beach at sunset fills the screen, then the camera pulls back and it turns out
// to be seen through a giant VI (our own lettering). The sun goes down inside the letters and the city lights
// up; then the camera goes back in for the night, and the sun comes up again. It loops without a cut.
// Pure C, whole numbers only.
#include <string.h>
#include "choc_screens.h"

#define ROWS 128
#define HORIZON 82
#define SUN_X 29
#define SUN_R 17

// The loop, in frames of 50 ms
#define OUT0 90   // the camera starts pulling back
#define OUT1 160  // the whole VI
#define SET0 110  // the sun starts to go down
#define SET1 300  // it's gone
#define NEON 292  // the letters light up
#define IN0 345   // the camera starts going back in
#define IN1 405   // back in the picture
#define RISE0 455 // the sun comes up
#define LOOP 540
#define STILL 205 // at rest: the VI, the sun half down

static uint64_t cv[ROWS]; // upright: bit c is column c

static void put(int c, int r, bool on) {
    if ((unsigned)c >= WIDE || (unsigned)r >= ROWS) return;
    if (on) cv[r] |= 1ull << c;
    else cv[r] &= ~(1ull << c);
}
static void send(uint8_t *up) { // into the screen's own order
    memset(up, 0, WIDE_BUF_SIZE);
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < WIDE; c++)
            if (cv[r] >> c & 1) up[(r >> 3) * WIDE + c] |= 1 << (r & 7);
}
static uint32_t hash(uint32_t v) {
    v = (v ^ v >> 15) * 0x2c1b3c6du;
    v = (v ^ v >> 12) * 0x297a2d39u;
    return v ^ v >> 15;
}
static int wave(int a) { // a sine: 256 steps around, -256..256
    a &= 255;
    int h = a & 127, v = h * (128 - h) / 16;
    return a < 128 ? v : -v;
}
static int ease(int u) { // 0..1024, slow at both ends
    return u <= 0 ? 0 : u >= 1024 ? 1024 : (int)((int64_t)u * u * (3 * 1024 - 2 * u) >> 20);
}
static int between(int f, int a, int b) { return ease((f - a) * 1024 / (b - a)); }

static const uint8_t bayer[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},  {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38},  {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41},  {51, 19, 59, 27, 49, 17, 57, 25}, {15, 47, 7, 39, 13, 45, 5, 37},  {63, 31, 55, 23, 61, 29, 53, 21}};
static uint64_t shade(int r, int level) { // a row of evenly spread dots: level 0..64
    uint64_t m = 0;
    for (int c = 0; c < 8; c++)
        if (bayer[r & 7][c] < level) m |= 0x0101010101010101ull << c;
    return m;
}
static uint64_t span(int a, int b) { // columns a..b
    if (a < 0) a = 0;
    if (b >= WIDE) b = WIDE - 1;
    return a > b ? 0 : (~0ull >> (63 - (b - a))) << a;
}

// ---------------------------------------------------------------- the beach

static const uint8_t towers[][3] = { // column, width, height
    {0, 5, 14}, {5, 6, 20}, {11, 4, 11}, {15, 5, 8}, {20, 4, 4}, {38, 4, 5}, {42, 5, 10}, {47, 6, 20}, {53, 4, 14}, {57, 7, 28}};

static void line(int x0, int y0, int x1, int y1, bool on) { // sixteenths of a dot
    int dx = x1 - x0, dy = y1 - y0, n = ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy)) / 16 + 1;
    for (int i = 0; i <= n; i++) put((x0 + dx * i / n + 8) >> 4, (y0 + dy * i / n + 8) >> 4, on);
}

static void palm(int bx, int by, int tx, int ty, int size, int f, int lit) { // a silhouette: foot, crown, length of a leaf; lit: how many leaves the moon has reached
    static const int8_t leaf[9][3] = {{-15, -4, 10}, {-13, -10, 8}, {-7, -15, 7}, {2, -16, 6}, {9, -13, 7}, {14, -8, 9}, {15, -1, 11}, {-12, 3, 10}, {10, 4, 10}}; // way out, and how far the tip hangs
    int sway = wave(f * 1024 / LOOP + bx * 3) * size / 160;
    tx = tx * 16 + sway, ty *= 16;
    for (int r = ty >> 4; r <= by; r++) { // the trunk bends, and gets thicker down
        int u = (r - (ty >> 4)) * 256 / (by - (ty >> 4)), x = tx + (bx * 16 - tx) * (u * u >> 8) / 256, w = size > 18 ? 1 + (u > 90) + (u > 200) : 1 + (u > 150);
        int a = (x >> 4) - w / 2, b = a + w, edge = bx < WIDE / 2 ? b + 1 : a - 1; // the side to the light has a bright edge
        cv[r] &= ~span(a - 1, b + 1);
        if (lit > 0 || r > HORIZON) put(edge, r, r % 4 != 0);
    }
    for (int k = 0; k < 9; k++) {
        int flutter = wave(f * 2560 / LOOP + k * 40) * size / 700, px = tx, py = ty;
        for (int i = 1; i <= size; i++) {
            int u = i * 256 / size, x = tx + leaf[k][0] * i + (sway * u >> 7), y = ty + leaf[k][1] * i + (leaf[k][2] * size * u >> 8) * u / 256 + (flutter * u >> 8);
            line(px, py, x, y, false), line(px, py + 16, x, y + 16, false);
            if (k < lit) line(px, py - 16, x, y - 16, true);
            if (i > 2 && i % 2 == 0) { // leaflets hang from it, longest in the middle
                int len = size * (256 - (u > 128 ? u - 128 : 128 - u)) / 60;
                line(x, y, x + (leaf[k][0] < 0 ? -len / 3 : len / 3) - leaf[k][0], y + len, false);
            }
            px = x, py = y;
        }
    }
}

static void beach(int f) {
    int day = 1024 - between(f, SET0, SET1); // the sun: 1024 up, 0 gone
    if (f >= RISE0) day = between(f, RISE0, LOOP);
    int sun = HORIZON + SUN_R + 3 - (SUN_R + 3 + 22) * day / 1024; // its middle

    for (int r = 0; r < HORIZON; r++) // the sky: brightest over the water
        cv[r] = shade(r, (5 + r * 37 / HORIZON) * day / 1024 + (r > HORIZON - 40 ? (r - HORIZON + 40) * (1024 - day) / 3072 : 0));
    for (int i = 0; i < 34; i++) { // stars
        uint32_t h = hash(i * 7 + 1);
        int      c = h % WIDE, r = (h >> 8) % 62;
        if (day < (int)(h >> 16 & 511) - 60 && (hash(i + f / 6 * 64) & 7)) {
            put(c, r, true);
            if (i < 3) put(c - 1, r, true), put(c + 1, r, true), put(c, r - 1, true), put(c, r + 1, true);
        }
    }
    for (int r = sun - SUN_R - 2; r < HORIZON; r++) { // the sun, with gaps that widen downwards
        int dy = r - sun, half = -1, dark = -1;
        if (r < 0) continue;
        while ((half + 1) * (half + 1) + dy * dy <= SUN_R * SUN_R) half++;
        while ((dark + 1) * (dark + 1) + dy * dy <= (SUN_R + 2) * (SUN_R + 2)) dark++;
        if (dark < 0) continue;
        cv[r] &= ~span(SUN_X - dark, SUN_X + dark);
        int low = dy + 3, gap = low > 0 && low % 5 < 1 + low / 6;
        if (half >= 0 && !gap) cv[r] |= span(SUN_X - half, SUN_X + half);
    }
    if (day < 420) // a crescent moon, up while the sun is down; it ends up inside the I
        for (int y = -7; y <= 7; y++)
            for (int x = -7; x <= 7; x++) {
                int d = x * x + y * y, at = 22 + day * 50 / 420;
                if (d <= 48) put(54 + x, at + y, d <= 21 && (x + 3) * (x + 3) + (y + 1) * (y + 1) > 15);
            }
    for (int i = 0; i < 3; i++) { // gulls
        int c = (f * 3 / 8 + i * 9 + (i == 1) * 3) % 150 - 20, r = 22 + i * 5 - (i == 1) * 9 + wave(f * 2 + i * 50) / 110, up = (f / 4 + i) % 3 - 1;
        if (f > RISE0 || day < 300) break;
        for (int k = -3; k <= 3; k++) {
            int y = r - (k < 0 ? -k : k) * up / 2;
            for (int d = -1; d <= 1; d++) put(c + k, y + d, false);
        }
        for (int k = -2; k <= 2; k++) put(c + k, r - (k < 0 ? -k : k) * up / 2, true);
    }
    for (unsigned i = 0; i < sizeof(towers) / sizeof(towers[0]); i++) { // the city; its windows come on one by one
        int x = towers[i][0], w = towers[i][1], h = towers[i][2];
        for (int r = HORIZON - h; r < HORIZON; r++) cv[r] &= ~span(x, x + w - 1);
        for (int r = HORIZON - h + 2; r < HORIZON - 1; r += 2)
            for (int c = x + 1; c < x + w - 1; c += 2) {
                uint32_t n = hash(c * 131 + r);
                if (n % 10 < 7 && day < (int)(n >> 8 & 511) + 30) put(c, r, true);
            }
        if (h > 19 && day < 500 && f / 10 % 2) put(x + w / 2, HORIZON - h - 2, true); // a light on the roof
    }

    for (int r = HORIZON; r < ROWS; r++) { // the water
        int d = r - HORIZON, wide = 4 + d / 3;
        cv[r] = d == 0 ? ~0ull : 0;
        if (d < 2) continue;
        int slow = f / (3 + d / 16);
        uint32_t h = hash(r * 97 + slow);
        if (d % 2 == 0 && (int)(h & 1023) < day + 160) { // the sun's path; the city's glow by night
            int half = wide * (90 + (h >> 10 & 127)) / 200 + 1, off = (int)(h >> 20 & 7) - 3;
            cv[r] |= span(SUN_X + off - half, SUN_X + off + half);
            if (h >> 28 & 1) cv[r] &= ~span(SUN_X + off - 1, SUN_X + off + 1);
        }
        if (d % 3 == 0) { // ripples, bigger and faster up close
            uint32_t k = hash(r * 31);
            int      len = 1 + d / 9;
            for (int j = 0; j < 2; j++) {
                int c = (int)((k >> j * 9 & 255) + f * 84 * (1 + d / 12) / LOOP) % 84 - 10 + j;
                cv[r] |= span(c, c + len);
            }
        }
        if (day < 400 && d < 18 && d % 2) // the windows on the water
            for (int c = 1; c < WIDE; c += 5)
                if ((c < 20 || c > 42) && (hash(c * 17 + r + f / 7 * 512) & 3) == 0) put(c + (d & 2) / 2, r, true);
    }
    int b = f % 270 - 14; // a speedboat, with its wake
    if (b * 3 / 8 < WIDE + 30) {
        int c = b * 3 / 8 * 5 / 4, r = HORIZON + 13 + (f / 5 & 1);
        for (int y = r - 4; y <= r + 2; y++) cv[y] &= ~span(c - 9, c + 6);
        cv[r - 1] |= span(c - 4, c + 5), cv[r] |= span(c - 3, c + 3), cv[r - 2] |= span(c - 1, c + 1), put(c - 1, r - 3, true);
        for (int k = 5; k < 22; k++)
            if ((hash(k + f / 2 * 64) & 15) > (uint32_t)k / 2) put(c - k, r + 1 - (k < 9 && k % 2), true);
    }

    palm(2, 127, 14, 38, 17, f, (420 - day) / 30);
    palm(62, 127, 57, 62, 11, f + 60, (420 - day) / 30);
}

// ---------------------------------------------------------------- the letters

static const int8_t vi[][2] = { // the middle is (0, 0)
    {-31, -50}, {-14, -50}, {-8, -2}, {2, -50}, {13, -50}, {-2, 50}, {-15, 50}, // V: a heavy left stroke, a thin right one
    {18, -50}, {31, -50}, {31, 50}, {18, 50}};                                   // I
static const uint8_t next[] = {1, 2, 3, 4, 5, 6, 0, 8, 9, 10, 7};
#define EDGES 11
#define EYE 24   // the camera goes through the middle of the I
#define CLOSE 150 // how close: 1024 is the whole VI

static void letters(uint64_t *in, int s) { // s: 0 inside the I .. 1024 the whole VI
    int dist = CLOSE + (1024 - CLOSE) * s / 1024, cx = (EYE * 1024 + 512) * (1024 - s) / 1024; // 1024 to a dot
    for (int r = 0; r < ROWS; r++) {
        int y = (2 * r - (ROWS - 1)) * dist / 2, x[4], n = 0;
        for (int e = 0; e < EDGES; e++) {
            const int8_t *p = vi[e], *q = vi[next[e]];
            if ((p[1] * 1024 > y) == (q[1] * 1024 > y) || n == 4) continue;
            int at = p[0] * 1024 + (y - p[1] * 1024) / (q[1] - p[1]) * (q[0] - p[0]), c = WIDE / 2 * 16 + (at - cx) * 16 / dist, i = n++;
            for (; i && x[i - 1] > c; i--) x[i] = x[i - 1];
            x[i] = c;
        }
        // (the V has up to 4 crossings, the I has 2 more: fill the I by itself)
        in[r] = 0;
        for (int i = 0; i + 1 < n; i += 2) in[r] |= span((x[i] + 8) >> 4, ((x[i + 1] + 8) >> 4) - 1);
        if (y > -50 * 1024 && y < 50 * 1024) in[r] |= span((WIDE / 2 * 16 + (18 * 1024 - cx) * 16 / dist + 8) >> 4, ((WIDE / 2 * 16 + (31 * 1024 - cx) * 16 / dist + 8) >> 4) - 1);
    }
}

void vi_sunset_render(const idle_in_t *in, uint8_t *up) {
    static uint64_t mask[ROWS];
    int f = in->rest ? STILL : (int)(in->t / 50 % LOOP), s = f < IN0 ? between(f, OUT0, OUT1) : 1024 - between(f, IN0, IN1);
    beach(f);
    if (s) {
        letters(mask, s);
        int sheen = (f - OUT1 - 12) * 3 - 40; // a gleam crosses once it's all there
        bool neon = f == NEON || f == NEON + 3 || f == NEON + 4 || f >= NEON + 9; // it flickers on
        for (int r = 0; r < ROWS; r++) {
            uint64_t m = mask[r], a = r ? mask[r - 1] : m, b = r < ROWS - 1 ? mask[r + 1] : m;
            uint64_t less = m & (m << 1 | 1) & (m >> 1 | 1ull << 63) & a & b;  // without its edge
            uint64_t v    = (cv[r] & less) | (m & ~less);                       // the edge is lit
            uint64_t a2 = r > 1 ? mask[r - 2] : a, b2 = r < ROWS - 2 ? mask[r + 2] : b;
            if (neon) v |= m & ~(m & (m << 2 | 3) & (m >> 2 | 3ull << 62) & a2 & b2);
            uint64_t gap = neon ? 0 : less & ~(m & (m << 2 | 3) & (m >> 2 | 3ull << 62) & a2 & b2); // and a dark line inside it
            v &= ~gap;
            if (f > OUT1 && f < IN0) v |= m & span(sheen - r / 3 + 20, sheen - r / 3 + 23);
            cv[r] = v;
        }
    }
    send(up);
}

// ---------------------------------------------------------------- VI outline
// The Unicorne's VI (screen_vi in idle_screens.c), drawn for all 64x128 dots: a pen traces four corners up close,
// then the camera pulls back while the rest of the outline draws in, it fills like a sunset, and it clears to start over.

static const int8_t ol[EDGES][2] = { // the middle is (0, 0); joined up as in next[]
    {-31, -59}, {-17, -59}, {-6, 26}, {2, -59}, {12, -59}, {-2, 59}, {-16, 59}, // V
    {18, -59}, {31, -59}, {31, 59}, {18, 59}};                                   // I
static const uint8_t ol_shot[4][2] = {{6, 0}, {2, 3}, {7, 8}, {4, 5}}; // the edge into a corner, the edge out of it (edge e goes from point e to next[e])
static const uint8_t ol_order[EDGES] = {1, 2, 3, 4, 5, 6, 0, 7, 8, 9, 10};         // when each starts growing
#define OL_SHOTS 4
#define OL_SHOT 24         // frames for a corner
#define OL_BEFORE (22 * 16) // traced before the corner, and after it (sixteenths of a dot)
#define OL_AFTER (12 * 16)
#define OL_CLOSE 1152      // how close: 256 is the whole VI
#define OL_OUT 38          // frames: pulling back, filling, holding, clearing
#define OL_FILL 18
#define OL_HOLD 120
#define OL_CLEAR 14
#define OL_FILL0 (OL_SHOTS * OL_SHOT + OL_OUT)
#define OL_CLEAR0 (OL_FILL0 + OL_FILL + OL_HOLD)

static int root(uint32_t v) {
    uint32_t r = 0;
    for (uint32_t b = 1u << 15; b; b >>= 1)
        if ((r + b) * (r + b) <= v) r += b;
    return (int)r;
}
static void ol_at(int e, int t, int *x, int *y) { // t (0..4096) of the way along an edge
    const int8_t *p = ol[e], *q = ol[next[e]];
    *x = p[0] * 16 + (q[0] - p[0]) * t / 256, *y = p[1] * 16 + (q[1] - p[1]) * t / 256;
}
static void stroke(int x0, int y0, int x1, int y1, int thick, int gone) { // gone: 0 all there .. 16 nothing left
    int dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = (ax > ay ? ax : ay) / 16 + 1, o = (thick - 1) * 8;
    for (int i = 0; i <= n; i++) {
        int c = (x0 + dx * i / n - o + 8) >> 4, r = (y0 + dy * i / n - o + 8) >> 4;
        if (r <= -thick || r >= ROWS) continue;
        if (gone && (int)(hash((uint32_t)(r / 2 * 64 + c / 2)) & 15) < gone) continue;
        for (int k = 0; k < thick; k++)
            if ((unsigned)(r + k) < ROWS) cv[r + k] |= span(c, c + thick - 1);
    }
}

void vi_outline_render(const idle_in_t *in, uint8_t *up) {
    static uint64_t inside[ROWS];
    static int      len[EDGES];
    if (!len[0]) {
        for (int e = 0; e < EDGES; e++) {
            int dx = (ol[next[e]][0] - ol[e][0]) * 16, dy = (ol[next[e]][1] - ol[e][1]) * 16;
            len[e] = root((uint32_t)(dx * dx + dy * dy));
        }
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < WIDE; c++) {
                int  X = 2 * c - (WIDE - 1), Y = 2 * r - (ROWS - 1);
                bool on = false;
                for (int e = 0; e < EDGES; e++) {
                    const int8_t *p = ol[e], *q = ol[next[e]];
                    if ((2 * p[1] > Y) == (2 * q[1] > Y)) continue;
                    int d = q[1] - p[1], a = (X - 2 * p[0]) * d, b = (q[0] - p[0]) * (Y - 2 * p[1]);
                    if (d > 0 ? a < b : a > b) on = !on;
                }
                if (on) inside[r] |= 1ull << c;
            }
    }
    int f = in->rest ? OL_FILL0 + OL_FILL : (int)(in->t / 50 % (OL_CLEAR0 + OL_CLEAR)), out0 = OL_SHOTS * OL_SHOT;
    int lo[EDGES] = {0}, hi[EDGES] = {0}, zoom = 256, cx = 0, cy = 0, px = 0, py = 0;
    for (int k = 0; k < OL_SHOTS && k * OL_SHOT <= f; k++) { // the corners traced so far
        int a = ol_shot[k][0], b = ol_shot[k][1], l1 = len[a] < OL_BEFORE ? len[a] : OL_BEFORE, l2 = len[b] < OL_AFTER ? len[b] : OL_AFTER;
        int d = (f - k * OL_SHOT) * (l1 + l2) / (OL_SHOT - 4), sx, sy, ex, ey; // how far the pen has gone
        if (d > l1 + l2) d = l1 + l2;
        lo[a] = 4096 - l1 * 4096 / len[a], hi[a] = d < l1 ? lo[a] + d * 4096 / len[a] : 4096;
        if (d > l1) hi[b] = (d - l1) * 4096 / len[b];
        if (d < l1) ol_at(a, hi[a], &px, &py);
        else ol_at(b, hi[b], &px, &py);
        ol_at(a, lo[a], &sx, &sy), ol_at(b, l2 * 4096 / len[b], &ex, &ey); // the camera goes from the pen's start to the corner
        int t = ease((f - k * OL_SHOT) * 1024 / (OL_SHOT - 2));
        cx = sx + ((ol[b][0] * 16 + ex) / 2 - sx) * t / 1024, cy = sy + ((ol[b][1] * 16 + ey) / 2 - sy) * t / 1024;
    }
    if (f < out0) zoom = OL_CLOSE;
    else {
        int s = f < OL_FILL0 ? ease((f - out0) * 1024 / OL_OUT) : 1024;
        zoom = OL_CLOSE + (256 - OL_CLOSE) * s / 1024, cx = cx * (1024 - s) / 1024, cy = cy * (1024 - s) / 1024;
        for (int i = 0; i < EDGES; i++) { // every piece grows out to its whole edge
            int e = ol_order[i], p = (f - out0 - i * 2) * 4096 / 14;
            p = p < 0 ? 0 : p > 4096 ? 4096 : p;
            lo[e] -= lo[e] * p / 4096, hi[e] += (4096 - hi[e]) * p / 4096;
        }
    }
    memset(cv, 0, sizeof(cv));
    int gone = f < OL_CLEAR0 ? 0 : (f - OL_CLEAR0 + 1) * 16 / OL_CLEAR;
    if (f >= OL_FILL0) { // dense at the top, thinning like a sunset; a gleam crosses twice
        int a = f - OL_FILL0, full = gone ? 16 - gone : a < OL_FILL ? a * 16 / OL_FILL : 16, gleam = (a - OL_FILL) % (OL_HOLD / 2) * 2 - 22;
        for (int r = 0; r < ROWS; r++) {
            uint64_t clear = r < 8 || r > 119 ? 0 : inside[r] & inside[r] << 3 & inside[r] >> 3; // a dark line inside the outline
            cv[r] = clear & shade(r, (38 - r * 32 / ROWS) * full / 16);
            if (a >= OL_FILL && !gone) cv[r] ^= inside[r] & span(gleam - r / 3 + 21, gleam - r / 3 + 25);
        }
    }
    for (int e = 0; e < EDGES; e++) {
        if (hi[e] <= lo[e]) continue;
        int x0, y0, x1, y1;
        ol_at(e, lo[e], &x0, &y0), ol_at(e, hi[e], &x1, &y1);
        stroke(WIDE * 8 - 8 + (x0 - cx) * zoom / 256, ROWS * 8 - 8 + (y0 - cy) * zoom / 256, WIDE * 8 - 8 + (x1 - cx) * zoom / 256, ROWS * 8 - 8 + (y1 - cy) * zoom / 256, zoom > 512 ? 3 : 2, gone);
    }
    if (f < out0 && f % OL_SHOT < OL_SHOT - 4) { // the pen
        int c = (WIDE * 8 - 8 + (px - cx) * zoom / 256 + 8) >> 4, r = (ROWS * 8 - 8 + (py - cy) * zoom / 256 + 8) >> 4;
        for (int d = -3; d <= 3; d++)
            if ((unsigned)(r + d) < ROWS) cv[r + d] |= span(c - (d == 3 || d == -3 ? 1 : d == 2 || d == -2 ? 2 : 3), c + (d == 3 || d == -3 ? 1 : d == 2 || d == -2 ? 2 : 3));
    }
    send(up);
}
