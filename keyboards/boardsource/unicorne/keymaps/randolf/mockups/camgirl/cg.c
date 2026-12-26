// Camera girl: the screen is a handheld camcorder. A twin-tailed girl walks up from down the street,
// leans in, grabs the camera, taps the lens, notices it's recording, gets flustered ("BAKA"),
// looks away, then shoves it - whip pan - and the operator slowly pans back to an empty street.
// Whole-number math only (RP2040, no FPU). Needs: W H cv sh bayer dither_mask hash ease, art.h.

#include "art.h"

#define CG_LOOP 16500
#define CG_EYE 51 // the horizon, and her eye line (the camera is at her eye height)
enum { E_OPEN, E_SIDE, E_SHUT, E_HALF, E_BLINK, E_WIDE };
enum { M_SMILE, M_FLAT, M_POUT, M_SHOUT, M_HMPH, M_OOH };

static uint32_t cg_ly[H], cg_lm[H]; // a layer: lit pixels, and the area it hides
static int      cg_off[H];          // per-row sideways camera offset (pan + shake + tilt)
static int      cg_dy;              // vertical shake

static int      fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static uint32_t cg_fill(uint32_t v) { // everything between the first and last lit column
    if (!v) return 0;
    int a = __builtin_ctz(v), b = 31 - __builtin_clz(v);
    return (b >= 31 ? 0xFFFFFFFFu : (1u << (b + 1)) - 1) & ~((1u << a) - 1);
}
static uint32_t rev(uint32_t v, int n) { // mirror n bits
    uint32_t o = 0;
    for (int i = 0; i < n; i++)
        if (v >> i & 1) o |= 1u << (n - 1 - i);
    return o;
}

// Sprite rows (bit c = column c, w wide, h tall) scaled by s/256 into the layer, sprite point (ax, ay)
// landing on screen (sx, sy). tail repeats the last row down to the bottom; cam follows the camera.
static bool cg_edge; // the sprite's own column 0 is a screen edge (hands): hide everything from there in
static void cg_blit(const uint32_t *spr, int w, int h, int ax, int ay, int sx, int sy, int s, bool mirror, bool tail, bool cam) {
    for (int r = 0; r < H; r++) {
        int sr = ay + fdiv((r - sy - (cam ? cg_dy : 0)) * 256, s);
        if (sr < 0) continue;
        if (sr >= h) {
            if (!tail) continue;
            sr = h - 1;
        }
        uint32_t src = spr[sr], fill = cg_fill(src | (cg_edge && src ? 1u : 0)), lit = 0, m = 0;
        if (!fill) continue;
        int o = cam ? cg_off[r] : 0;
        for (int c = 0; c < W; c++) {
            int sc = ax + fdiv((c - sx - o) * 256, s);
            if (sc < 0 || sc >= w) continue;
            if (mirror) sc = w - 1 - sc;
            if (src >> sc & 1) lit |= 1u << c;
            if (fill >> sc & 1) m |= 1u << c;
        }
        cg_ly[r] = (cg_ly[r] & ~m) | lit;
        cg_lm[r] |= m;
    }
}

static void cg_flush(void) { // put the layer on the canvas with a 1 px dark edge, and clear it
    for (int r = 0; r < H; r++) {
        uint32_t m = cg_lm[r] | (r > 0 ? cg_lm[r - 1] : 0) | (r < H - 1 ? cg_lm[r + 1] : 0);
        m |= m << 1 | m >> 1;
        cv[r] = (cv[r] & ~m) | cg_ly[r];
    }
    memset(cg_ly, 0, sizeof cg_ly), memset(cg_lm, 0, sizeof cg_lm);
}

// ---- the street: skyline above the horizon, a road running away below it
static void cg_world(void) {
    for (int r = 0; r < H; r++) {
        int      y   = r - cg_dy;
        uint32_t row = 0;
        for (int c = 0; c < W; c++) {
            int  x = c - cg_off[r], on = 0;
            if (y < CG_EYE) {
                int      b = fdiv(x + 4096, 7), bx = x + 4096 - b * 7;
                uint32_t hh = hash((uint32_t)b * 2654435761u);
                int      top = CG_EYE - 4 - (int)(hh % 14);
                on = (y == top && bx < 6) || ((bx == 0 || bx == 5) && y > top) ||
                     (bx >= 2 && bx <= 3 && y > top + 1 && (y - top) % 3 == 0 && (hash(hh + (uint32_t)y) & 3) == 0);
            } else if (y == CG_EYE) {
                on = 1;
            } else {
                int d = y - CG_EYE, e = d * 26 / 76;
                on = x == 16 - e || x == 15 + e || (x == 15 && (1024 / d) >> 4 & 1) || (x == 16 && (1024 / d) >> 4 & 1);
            }
            if (on) row |= 1u << c;
        }
        cv[r] = row;
    }
}

// ---- her
static void cg_walker(int t, int s) { // full body, s/256 size, feet stepping
    uint32_t b[27];
    memcpy(b, cg_body, sizeof cg_body);
    const uint32_t *legs = (t / 220) & 1 ? cg_legs1 : cg_legs2;
    for (int i = 0; i < 4; i++) b[23 + i] = legs[i];
    cg_blit(b, 18, 27, 9, 7, 16, CG_EYE - ((t / 220) & 1) * s / 256, s, false, false, true);
}

static void cg_face_at(int eye, int mouth, bool blush, bool vein, int zoom, int dy) {
    uint32_t f[72];
    memcpy(f, cg_face, sizeof f);
    for (int i = 0; i < 7; i++) {
        uint32_t e = cg_eyes[eye][i], re = (eye == E_SIDE && i > 1) ? e : rev(e, 6);
        f[18 + i] |= e << 8 | re << 18;
    }
    for (int i = 0; i < 4; i++) f[28 + i] |= (uint32_t)cg_mouths[mouth][i] << 13;
    if (blush) f[25] |= 1u << 11 | 1u << 13 | 1u << 18 | 1u << 20, f[26] |= 1u << 10 | 1u << 12 | 1u << 19 | 1u << 21;
    if (vein) { // the cross-popping-vein mark, over the hair
        static const uint8_t v[5] = {0x0A, 0x1B, 0x00, 0x1B, 0x0A};
        for (int i = 0; i < 5; i++) f[i] = (f[i] & ~(0x7Fu << 24)) | (uint32_t)v[i] << 25;
    }
    cg_blit(f, 32, 72, 16, 21, 16, CG_EYE + dy, zoom, false, true, true);
}

// ---- overlays
static const char     cg_chars[] = "0123456789:ABCEHKMPRT!-";
static const uint16_t cg_font[]  = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF, 0x0410, 0x2BED,
                                    0x6BAE, 0x7927, 0x79A7, 0x5BED, 0x5BAD, 0x5FED, 0x7BE4, 0x6BAD, 0x7492, 0x2482, 0x01C0};
static void cg_text(const char *str, int top, int left, int k) { // 3x5 letters, k times the size, on a dark edge
    for (int pass = 0; pass < 2; pass++) {
        int x = left;
        for (const char *s = str; *s; s++, x += 4 * k) {
            const char *p = strchr(cg_chars, *s);
            if (!p) continue;
            for (int i = 0; i < 15; i++)
                if (cg_font[p - cg_chars] >> (14 - i) & 1)
                    for (int a = 0; a < k; a++)
                        for (int b = 0; b < k; b++) {
                            int c = x + i % 3 * k + a, r = top + i / 3 * k + b;
                            if (pass == 0) {
                                for (int rr = r - 1; rr <= r + 1; rr++)
                                    if (rr >= 0 && rr < H) cv[rr] &= ~sh(7u, c - 1);
                            } else if (c >= 0 && c < W && r >= 0 && r < H)
                                cv[r] |= 1u << c;
                        }
        }
    }
}

static void cg_ring(int cx, int cy, int rad) { // midpoint circle
    int x = rad, y = 0, e = 1 - rad;
    while (x >= y) {
        int pts[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
        for (int i = 0; i < 8; i++) {
            int c = cx + pts[i][0], r = cy + pts[i][1];
            if (c >= 0 && c < W && r >= 0 && r < H) cv[r] |= 1u << c;
        }
        y++;
        if (e < 0) e += 2 * y + 1;
        else x--, e += 2 * (y - x) + 1;
    }
}

static void cg_hud(uint32_t now) {
    static const uint8_t br[4] = {0x0F, 0x01, 0x01, 0x01}; // a corner bracket
    for (int i = 0; i < 4; i++) {
        cv[1 + i] |= sh(br[i], 1) | sh(rev(br[i], 4), 27);
        cv[126 - i] |= sh(br[i], 1) | sh(rev(br[i], 4), 27);
    }
    if ((now / 500) & 1) cv[4] |= 0x1Cu << 2, cv[5] |= 0x3Eu << 1, cv[6] |= 0x3Eu << 1, cv[7] |= 0x3Eu << 1, cv[8] |= 0x1Cu << 2; // ● (rows 4..8)
    cg_text("REC", 4, 9, 1);
    char     tc[6];
    uint32_t sec = now / 1000;
    tc[0] = '0' + (char)(sec / 600 % 6), tc[1] = '0' + (char)(sec / 60 % 10), tc[2] = ':', tc[3] = '0' + (char)(sec % 60 / 10), tc[4] = '0' + (char)(sec % 10), tc[5] = 0;
    cg_text(tc, 119, 7, 1);
}

static int cg_jit(uint32_t t, int amp) { return amp ? (int)(hash(t / 50 * 7919u) % (uint32_t)(2 * amp + 1)) - amp : 0; }

// ---- the timeline (ms into the loop)
#define T_WALK 2000   // she appears far down the street
#define T_NEAR 7000   // close enough: dissolve to the close-up
#define T_LEAN 7400   // leans in, curious
#define T_GRAB 8600   // grabs the camera
#define T_TAP 9100    // taps the lens, x3
#define T_SEE 10700   // ...it's recording
#define T_BAKA 11300  // flustered
#define T_HMPH 12500  // looks away
#define T_SHOVE 13200 // palm at the lens
#define T_WHIP 13700  // shoved: whip pan
#define T_BACK 14900  // the operator slowly pans back
static const int cg_taps[3] = {9350, 9850, 10350};

void cg_render(uint32_t now) {
    int t = (int)(now % CG_LOOP);
    // ---- the camera
    int pan = 0, jx = 0, jy = 0, tilt = 0;
    if (t < T_GRAB) jx = (int)(hash(now / 700) % 3) - 1;                      // handheld drift
    if (t >= T_GRAB && t < T_GRAB + 350) jx = cg_jit(now, 2), jy = cg_jit(now + 3, 1), tilt = (T_GRAB + 350 - t) / 12 * ((t / 100) & 1 ? 1 : -1);
    for (int i = 0; i < 3; i++)
        if (t >= cg_taps[i] && t < cg_taps[i] + 150) jx = cg_jit(now, 1), jy = (t - cg_taps[i]) < 60 ? -1 : 0;
    if (t >= T_BAKA && t < T_HMPH) jx = cg_jit(now, 1);
    if (t >= T_WHIP && t < T_BACK) {
        int u = t - T_WHIP;
        pan  = u < 400 ? 112 * ease(u * 256 / 400) / 256 : 112;
        tilt = u < 400 ? 40 * u / 400 : u < 800 ? 40 - 40 * (u - 400) / 400 : 0;
        if (u >= 400) jx = cg_jit(now, u < 700 ? 2 : 1), jy = u < 600 ? cg_jit(now + 9, 1) : 0;
    } else if (t >= T_BACK) {
        int u = t - T_BACK;
        pan = 112 - 112 * ease(u * 256 / (CG_LOOP - T_BACK)) / 256;
    }
    for (int r = 0; r < H; r++) cg_off[r] = pan + jx + ((r - 64) * tilt >> 8);
    cg_dy = jy;

    cg_world();

    // ---- her
    if (t >= T_WALK && t < T_NEAR + 400) {
        int u = t < T_NEAR ? t - T_WALK : T_NEAR - T_WALK;
        int d = 2560 - (2560 - 768) * u / (T_NEAR - T_WALK); // distance, Q8: 10 -> 3
        cg_walker(t, 3 * 65536 / d);
        if (t >= T_NEAR) { // dissolve into the close-up
            uint32_t ly[H], lm[H];
            memcpy(ly, cg_ly, sizeof ly), memcpy(lm, cg_lm, sizeof lm);
            memset(cg_ly, 0, sizeof cg_ly), memset(cg_lm, 0, sizeof cg_lm);
            cg_face_at(E_OPEN, M_FLAT, false, false, 160 + 96 * ease((t - T_NEAR) * 256 / 400) / 256, 0); // she steps right up
            int lv = 4 + (t - T_NEAR) * 13 / 300;
            for (int r = 0; r < H; r++) {
                uint32_t dm = dither_mask(r, lv);
                cg_ly[r] = (ly[r] & ~dm) | (cg_ly[r] & dm), cg_lm[r] = (lm[r] & ~dm) | (cg_lm[r] & dm);
            }
        }
    } else if (t >= T_NEAR + 400 && t < T_WHIP + 400) {
        int eye = E_OPEN, mouth = M_SMILE, zoom = 256, dy = (t / 600) & 1;
        bool blush = false, vein = false;
        if (t < T_GRAB) {
            if (t > 8050 && t < 8170) eye = E_BLINK;
        }
        if (t >= T_GRAB) eye = E_OPEN, mouth = M_OOH;
        if (t >= T_TAP) eye = E_HALF, mouth = M_FLAT;
        if (t >= T_SEE) eye = E_WIDE, mouth = M_OOH, blush = true, dy = 0;
        if (t >= T_BAKA) eye = E_SHUT, mouth = M_SHOUT, vein = true, dy = -((t / 120) & 1);
        if (t >= T_HMPH) eye = E_SIDE, mouth = M_HMPH, dy = 0;
        if (t >= T_SHOVE) eye = E_SHUT, mouth = M_SHOUT;
        cg_face_at(eye, mouth, blush, vein, zoom, dy);
    }
    cg_flush();

    // ---- her hands, at the lens (they don't follow the camera)
    if (t >= T_GRAB && t < T_SHOVE) { // fingers curl round both edges of the camera
        int in = t - T_GRAB < 200 ? 12 - 12 * (t - T_GRAB) / 200 : 0, r0 = 66 + ((t / 400) & 1);
        cg_edge = true;
        cg_blit(cg_grip, 11, 20, 0, 0, -in, r0, 256, false, false, false);
        if (t < T_TAP || t >= T_SEE + 150) cg_blit(cg_grip, 11, 20, 10, 0, 21 + in, r0 + 2, 256, true, false, false);
        cg_edge = false;
    }
    if (t >= T_TAP && t < T_SEE + 150) { // the finger: rises, taps three times, leaves
        int tip = t < T_TAP + 200 ? 140 - 50 * (t - T_TAP) / 200 : t > T_SEE ? 90 + 60 * (t - T_SEE) / 150 : 90;
        int s   = 384;
        for (int i = 0; i < 3; i++) {
            int u = t - (cg_taps[i] - 150);
            if (u >= 0 && u < 300) {
                int k = u < 150 ? u : 300 - u; // in, then back out
                tip = 90 - 30 * k / 150, s = 384 + 128 * k / 150;
            }
        }
        cg_blit(cg_finger, 16, 22, 8, 0, 21, tip, s, false, true, false);
    }
    if (t >= T_SHOVE && t < T_SHOVE + 400) { // the palm comes at the lens...
        int e = ease((t - T_SHOVE) * 256 / 400);
        cg_blit(cg_palm, 26, 32, 13, 16, 16, 150 - 70 * e / 256, 256 + 64 * e / 256, false, true, false);
    }
    cg_flush();

    // ---- on the lens
    if (t >= cg_taps[0] && t < CG_LOOP) { // a fingerprint smudge where she tapped; fades as the camera pans back
        int lv = t < T_BACK ? 4 : 4 * (CG_LOOP - t) / (CG_LOOP - T_BACK);
        for (int r = 52; r <= 68; r++)
            for (int c = 13; c <= 29; c++) {
                int dx = c - 21, dy = r - 60;
                if (dx * dx + dy * dy < 50 && bayer(c, r) < lv && (hash((uint32_t)(c * 64 + r)) & 1)) cv[r] ^= 1u << c;
            }
    }
    for (int i = 0; i < 3; i++)
        if (t >= cg_taps[i] && t < cg_taps[i] + 250) {
            cg_ring(21, 60, 3 + (t - cg_taps[i]) * 10 / 250);
            cg_text("TAP", 12 + 6 * i, i == 1 ? 3 : 17, 1);
        }
    if (t >= T_WHIP && t < T_WHIP + 500) { // motion streaks
        for (int k = 0; k < 14; k++) {
            uint32_t h = hash(now / 50 * 131u + (uint32_t)k);
            cv[h % H] |= sh(0xFFFFu >> (h >> 8 & 7), (int)(h >> 12 & 31) - 12);
        }
    }
    if (t >= T_SHOVE + 400 && t < T_WHIP) memset(cv, 0, sizeof cv); // ...and covers it
    // ---- what she says
    if (t >= T_SEE && t < T_BAKA) cg_text("!", 14, 13, 2);
    if (t >= T_BAKA && t < T_HMPH) {
        int k = t - T_BAKA < 150 ? 1 : 2;
        cg_text("BAKA", 12 + cg_jit(now, 1), k == 2 ? 1 : 9, k);
    }
    if (t >= T_HMPH && t < T_SHOVE) cg_text("HMPH", 14, 1, 2);
    cg_hud(now);
}
