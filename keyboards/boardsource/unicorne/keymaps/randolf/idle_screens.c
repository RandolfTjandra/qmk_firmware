// Right-screen idle screens. See idle_screens.h.
//
// Everything is drawn on an upright canvas (the view from your seat, 32 wide x 128 tall):
// one uint32_t per row, bit c = column c (0 = left). That makes sliding, masking and
// echoes simple bit operations. The canvas is converted to the panel's raw layout at the end.
#include "idle_screens.h"
#include "idle_art.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define W 32
#define H 128
#define FRAME_MS 50

uint32_t idle_cv[H];   // the canvas (shared with the screens in screens/)
uint32_t idle_logo[H]; // the katakana logo, upright (face in rows 0..32, ランドルフ below)
#define cv idle_cv
#define logo idle_logo

// ---------------------------------------------------------------- canvas helpers

static uint32_t sh(uint32_t v, int d) { // move a row's pixels right (d > 0) or left (d < 0)
    if (d >= W || d <= -W) return 0;
    return d >= 0 ? v << d : v >> -d;
}

static void set(int c, int r) {
    if (c >= 0 && c < W && r >= 0 && r < H) cv[r] |= 1u << c;
}

static bool get(int c, int r) {
    return c >= 0 && c < W && r >= 0 && r < H && (cv[r] >> c & 1);
}

static uint32_t span(int c0, int c1) { // columns c0..c1 inclusive
    uint32_t m = 0;
    for (int c = c0; c <= c1; c++)
        if (c >= 0 && c < W) m |= 1u << c;
    return m;
}

static uint8_t bayer(int c, int r) {
    static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return m[r & 3][c & 3];
}

static uint32_t dither_mask(int r, int level) { // columns of row r where bayer < level
    uint32_t m = 0;
    for (int c = 0; c < W; c++)
        if (bayer(c, r) < level) m |= 1u << c;
    return m;
}

static uint32_t checker(int r) { return (r & 1) ? 0xAAAAAAAAu : 0x55555555u; }

static uint32_t hash(uint32_t x) {
    x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16;
    return x;
}

static uint32_t rng = 0x2545F491;
static uint32_t rnd(void) {
    rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    return rng;
}
static int rnd_range(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

// Dilate rows r0..r1 of src by 1px (incl. diagonals) and clear that area of the canvas,
// shifted by dx: lets a sprite sit "on top" of whatever is under it.
static void clear_halo(const uint32_t *src, int r0, int r1, int dx) {
    for (int r = r0 - 1; r <= r1 + 1; r++) {
        if (r < 0 || r >= H) continue;
        uint32_t m = 0;
        for (int k = r - 1; k <= r + 1; k++)
            if (k >= r0 && k <= r1) m |= src[k];
        m = m | m << 1 | m >> 1;
        cv[r] &= ~sh(m, dx);
    }
}

// The 80s light: a slanted band moving down the screen (leading edge at pos along r + c/2).
static void shine(int pos) {
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++) {
            int  d  = pos - (r + c / 2);
            bool on = get(c, r);
            bool v  = on;
            if (d >= 2 && d < 6)
                v = !on;
            else if ((d >= 0 && d < 2) || (d >= 6 && d < 9))
                v = on || bayer(c, r) < 5;
            else if (d == 12)
                v = !on;
            if (v) cv[r] |= 1u << c;
            else cv[r] &= ~(1u << c);
        }
}

static int ease(int t) { return t * t * (768 - 2 * t) / 65536; } // smoothstep, 0..256

// 5x7 Latin text from latin5x7 (only the characters in latin_chars), scale s, centred on cx.
static void text(const char *str, int top, int s, int cx, bool on) {
    int n = (int)strlen(str), x = cx - (n * 6 * s - s) / 2;
    for (; *str; str++, x += 6 * s) {
        const char *p = strchr(latin_chars, *str);
        if (!p) continue;
        const uint8_t *g = latin5x7[p - latin_chars];
        for (int gx = 0; gx < 5; gx++)
            for (int gy = 0; gy < 7; gy++)
                if (g[gx] >> gy & 1)
                    for (int a = 0; a < s; a++)
                        for (int b = 0; b < s; b++) {
                            int c = x + gx * s + a, r = top + gy * s + b;
                            if (c < 0 || c >= W || r < 0 || r >= H) continue;
                            if (on) cv[r] |= 1u << c;
                            else cv[r] &= ~(1u << c);
                        }
    }
}

// ---------------------------------------------------------------- the living face
//
// Only the eyes are redrawn (plus a sleep bubble and a z); the rest is the logo's own art.

#define EYE_TOP 11
enum { EYE_OPEN, EYE_HALF, EYE_SHUT, EYE_HAPPY };
static const uint8_t eyes[4][4] = { // 4x4, bit j = column j
    {0x6, 0xB, 0xD, 0x6}, // open:  .##. ##.# #.## .##.
    {0x0, 0xF, 0xD, 0x6}, // half:  lid closed over the top
    {0x0, 0x0, 0x9, 0x6}, // shut:  a relaxed curve
    {0x0, 0x6, 0x9, 0x0}, // happy: ^
};
static const uint8_t eye_cols[2] = {10, 18};

typedef struct {
    uint8_t eye, frames;
    int8_t  dx;
} face_step_t;

static const face_step_t face_awake[] = { // loops while you're around
    {EYE_OPEN, 60, 0}, {EYE_HALF, 1, 0},  {EYE_SHUT, 2, 0}, {EYE_HALF, 1, 0},  // blink
    {EYE_OPEN, 40, 0}, {EYE_OPEN, 16, -1}, {EYE_OPEN, 3, 0}, {EYE_OPEN, 16, 1}, // glance left, right
    {EYE_OPEN, 50, 0}, {EYE_HALF, 1, 0},  {EYE_SHUT, 1, 0}, {EYE_OPEN, 3, 0},  // double blink
    {EYE_HALF, 1, 0},  {EYE_SHUT, 1, 0},  {EYE_OPEN, 40, 0}, {EYE_HAPPY, 20, 0}, // happy
};
static const face_step_t face_drowsy[] = {
    {EYE_HALF, 14, 0}, {EYE_SHUT, 3, 0}, {EYE_HALF, 10, 0}, {EYE_SHUT, 2, 0},
};
static const face_step_t face_wake[] = { // startled awake
    {EYE_OPEN, 2, 0}, {EYE_SHUT, 1, 0}, {EYE_OPEN, 6, 0},
};
#define FACE_DROWSY_MS 6000 // dozes off this long after your last keypress

static bool     face_slept  = false; // fell asleep; play the startled wake-up next time
static uint32_t face_wake_t = 0;
static bool     face_waking = false;

// Step through a timeline; returns false if `f` is past its end.
static bool face_seq(const face_step_t *seq, int n, uint32_t f, bool loop, face_step_t *out) {
    uint32_t total = 0;
    for (int i = 0; i < n; i++) total += seq[i].frames;
    if (loop) f %= total;
    for (int i = 0; i < n; i++) {
        if (f < seq[i].frames) return *out = seq[i], true;
        f -= seq[i].frames;
    }
    return false;
}

static void draw_eye(int which, uint8_t eye, int dx, int jitter) {
    int ec = eye_cols[which] + jitter;
    for (int i = 0; i < 4; i++) { // clear just the eye's own box, then draw (glances may overlap its edge)
        cv[EYE_TOP + i] &= ~span(ec, ec + 3);
        cv[EYE_TOP + i] |= sh(eyes[eye][i], ec + dx);
    }
}

static void sleep_extras(uint32_t f) { // f = frames asleep
    static const uint8_t b1[] = {0x2, 0x5, 0x2}, b2[] = {0x0E, 0x11, 0x11, 0x11, 0x0E};
    static const uint8_t sizes[16] = {1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0, 0};
    uint32_t ph = f % 32, breath = f / 32;
    int      size = sizes[ph / 2];
    if (breath % 3 == 2 && ph >= 12) { // every third breath the bubble pops
        size = 0;
        if (ph < 15) {
            static const int8_t sp[8][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, 1}, {-1, 1}, {1, -1}};
            for (int i = 0; i < 8; i++)
                if ((sp[i][0] + sp[i][1] + (int)ph) % 2 == 0) set(21 + sp[i][1], 19 + sp[i][0]);
        }
    }
    if (size == 1)
        for (int i = 0; i < 3; i++) cv[18 + i] |= sh(b1[i], 20); // beside the mouth
    if (size == 2)
        for (int i = 0; i < 5; i++) cv[17 + i] |= sh(b2[i], 19);
    uint32_t age = f % 30; // a small z drifting up
    if (age < 22) {
        int r = 8 - (int)age / 5; // beside the right ear
        cv[r] |= sh(0x7, 29), cv[r + 1] |= sh(0x2, 29), cv[r + 2] |= sh(0x7, 29);
    }
}

// Draws the eyes over the logo face already on the canvas. force_eye >= 0 overrides the
// awake animation (the typing screen uses it for happy eyes); jitter nudges the eyes.
static void face_draw(const idle_in_t *in, int force_eye, int jitter) {
    face_step_t s = {EYE_OPEN, 1, 0};
    uint32_t    f = in->t / FRAME_MS;

    if (in->idle >= FACE_DROWSY_MS) {
        uint32_t df = (in->idle - FACE_DROWSY_MS) / FRAME_MS;
        if (!face_seq(face_drowsy, 4, df, false, &s)) {
            s          = (face_step_t){EYE_SHUT, 1, 0};
            face_slept = true;
            if (!in->rest) sleep_extras(df - 29); // bubble and z, until it's time to hold still
        }
        face_waking = false;
    } else if (face_slept || face_waking) {
        if (!face_waking) face_waking = true, face_wake_t = in->t, face_slept = false;
        if (!face_seq(face_wake, 3, (in->t - face_wake_t) / FRAME_MS, false, &s)) face_waking = false;
    } else if (force_eye >= 0) {
        s.eye = (uint8_t)force_eye;
    } else {
        face_seq(face_awake, sizeof(face_awake) / sizeof(face_awake[0]), f, true, &s);
    }
    for (int i = 0; i < 2; i++) draw_eye(i, s.eye, s.dx, jitter);
}

static void draw_face(int jitter) { // the logo's face rows (0..32)
    for (int r = 0; r < 33; r++) cv[r] |= sh(logo[r], jitter);
}

// ---------------------------------------------------------------- 0: Chiikawa

static void screen_chiikawa(const idle_in_t *in) {
    memcpy(cv, logo, sizeof(cv));
    face_draw(in, -1, 0);
}

// ---------------------------------------------------------------- 1: echo ランドルフ

static const uint8_t kana_rows[5][2] = {{33, 47}, {51, 64}, {69, 83}, {87, 100}, {105, 118}}; // ラ ン ド ル フ
static const uint8_t echo_stops[]    = {22, 15, 10, 6, 3, 0}; // px left of home at each step
#define ECHO_SHIFT 4     // the name sits a little right of centre, leaving room for echoes
#define ECHO_STEP 60     // ms per step
#define ECHO_STAGGER 170 // next kana starts this much later
#define ECHO_ENTRY (4 * ECHO_STAGGER + 6 * ECHO_STEP)
#define ECHO_SWEEP_EVERY 3600
#define ECHO_SWEEP_MS 1000

static void screen_echo(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    draw_face(0);
    uint32_t t = in->t;
    for (int i = 0; i < 5; i++) {
        int r0 = kana_rows[i][0], r1 = kana_rows[i][1];
        int n  = 6;
        if (!in->rest) {
            if (t < (uint32_t)(i * ECHO_STAGGER)) continue;
            n = (int)((t - i * ECHO_STAGGER) / ECHO_STEP) + 1;
            if (n > 6) n = 6;
        }
        for (int k = 0; k < n; k++) { // farthest copy first, so nearer ones cover it
            int off = ECHO_SHIFT - echo_stops[k];
            clear_halo(logo, r0, r1, off);
            for (int r = r0; r <= r1; r++) {
                uint32_t v = logo[r];
                cv[r] |= sh(k == n - 1 ? v : (v >> 1) & ~v, off); // solid, or just its left edge
            }
        }
        uint32_t land = i * ECHO_STAGGER + 5 * ECHO_STEP; // landing flash
        if (!in->rest && t >= land && t < land + 50)
            for (int r = r0 - 1; r <= r1 + 1; r++) {
                uint32_t m = logo[r] | logo[r - 1] | logo[r + 1];
                cv[r] |= sh(m | m << 1 | m >> 1, ECHO_SHIFT);
            }
    }
    face_draw(in, -1, 0);
    if (!in->rest && t >= ECHO_ENTRY + 1200) {
        uint32_t ph = (t - ECHO_ENTRY - 1200) % ECHO_SWEEP_EVERY;
        if (ph < ECHO_SWEEP_MS) shine(-12 + (H + W / 2 + 26) * ease((int)(ph * 256 / ECHO_SWEEP_MS)) / 256);
    }
}

// ---------------------------------------------------------------- 2: train departure board

#define TR_WIN0 22 // destination window rows [TR_WIN0, TR_WIN1)
#define TR_WIN1 104
#define TR_GAP 24
#define TR_EN_PITCH 17
#define TR_HOLD 50 // frames parked on ランドルフ

static int tr_jp_h(void) {
    int h = 0;
    for (int i = 0; i < 5; i++) h += kana_rows[i][1] - kana_rows[i][0] + 3;
    return h - 3;
}

static void tr_strip(int off) { // strip row s shows at window row s - off (repeating)
    int jp_h = tr_jp_h(), en_h = 7 * TR_EN_PITCH - 3, cycle = jp_h + TR_GAP + en_h + TR_GAP;
    for (int rep = -1; rep <= 1; rep++) {
        int base = TR_WIN0 - off + rep * cycle, y = 0;
        for (int i = 0; i < 5; i++) {
            for (int r = kana_rows[i][0]; r <= kana_rows[i][1]; r++, y++) {
                int rr = base + y;
                if (rr >= TR_WIN0 && rr < TR_WIN1) cv[rr] |= logo[r];
            }
            y += 3;
        }
        int en_top = base + jp_h + TR_GAP;
        for (int i = 0; i < 7; i++) {
            char s[2] = {"RANDOLF"[i], 0};
            uint32_t keep[H];
            memcpy(keep, cv, sizeof(cv));
            text(s, en_top + i * TR_EN_PITCH, 2, 16, true);
            for (int r = 0; r < H; r++) // clip to the window
                if (r < TR_WIN0 || r >= TR_WIN1) cv[r] = keep[r];
        }
    }
}

static void screen_train(const idle_in_t *in) {
    int jp_h = tr_jp_h(), en_h = 7 * TR_EN_PITCH - 3, cycle = jp_h + TR_GAP + en_h + TR_GAP;
    int win_h = TR_WIN1 - TR_WIN0, rest_top = (win_h - jp_h) / 2, park = -rest_top;

    static int scroll_frames = 0; // frames in one ticker cycle
    if (!scroll_frames)
        for (int o = park; o < park + cycle; scroll_frames++) o += (park + cycle - o > 14) ? 2 : 1;

    // replay the board up to this frame: hold, then one full ticker cycle, repeat
    uint32_t f   = in->rest ? 0 : (in->t / FRAME_MS) % (uint32_t)(TR_HOLD + scroll_frames);
    int      off = park, blank_until = -1, fi = 0;
    bool     en  = false;
    for (;;) {
        if (fi + TR_HOLD > (int)f) break;
        fi += TR_HOLD;
        int  o = park;
        bool done = false;
        while (o < park + cycle) {
            o += (park + cycle - o > 14) ? 2 : 1;
            int  rel  = o - park;
            bool want = rest_top + jp_h + TR_GAP - win_h / 2 < rel && rel < cycle + rest_top - win_h / 2;
            if (want != en) en = want, blank_until = fi + 3;
            if (fi == (int)f) {
                off  = o;
                done = true;
                break;
            }
            fi++;
        }
        if (done) break;
        en = false, off = park; // cycle complete: parked again
    }
    bool blank = (int)f < blank_until;

    memset(cv, 0, sizeof(cv));
    if (!blank) { // train-type badge: inverted plate
        for (int r = 0; r <= 14; r++) cv[r] = span(1, 30);
        if (!en)
            for (int i = 0; i < 12; i++) cv[2 + i] &= ~sh(train_kyuko[i], 16 - 23 / 2);
        else
            text("EXP", 4, 1, 16, false);
    }
    for (int c = 0; c < W; c++) { // line-colour strip, dashed
        if ((c / 2) % 2 == 0) set(c, 17);
        if (((c + 2) / 2) % 2 == 0) set(c, 18);
    }
    tr_strip(off);
    cv[107] |= 0x55555555u; // separator
    if (!blank) {
        text("11:26", 111, 1, 16, true); // no clock on the keyboard: Sakura's birthday instead
        if (!en) {
            for (int r = 119; r <= 127; r++) cv[r] |= span(11, 20);
            text("3", 120, 1, 16, false);
        } else {
            text("PF.3", 120, 1, 16, true);
        }
    }
}

// ---------------------------------------------------------------- 3: synthwave

#define SY_HORIZON 100
static const uint8_t stars[10][2] = {{2, 9}, {27, 4}, {5, 30}, {29, 22}, {1, 52}, {26, 44}, {30, 63}, {4, 70}, {24, 78}, {7, 86}};

static void screen_synth(const idle_in_t *in) {
    uint32_t f = in->rest ? 0 : in->t / FRAME_MS;
    memcpy(cv, synth_name, sizeof(cv));
    for (int i = 0; i < 10; i++) { // stars: mostly on, blink off briefly, sometimes sparkle
        int c = stars[i][0], r = stars[i][1], cyc = (int)((f + i * 37) % 60);
        if (in->rest || cyc < 52) set(c, r);
        if (!in->rest && cyc >= 20 && cyc < 24) set(c - 1, r), set(c + 1, r), set(c, r - 1), set(c, r + 1);
    }
    // sun: a disc half-set on the horizon; gaps in its lower part drift down and widen
    const float cx = 15.5f, cy = 97.0f, rad = 12.5f, stripe_top = cy - rad * 0.55f, period = 4.0f;
    float       phase = (float)(f % 40) / 40.0f;
    for (int y = (int)(cy - rad); y < SY_HORIZON - 1; y++) {
        if (y >= stripe_top) {
            float depth = (y - stripe_top) / (SY_HORIZON - stripe_top);
            float pos   = y - stripe_top - phase * period;
            pos -= period * (float)(int)(pos / period);
            if (pos < 0) pos += period;
            if (pos < 1.0f + depth * 1.2f) continue;
        }
        for (int x = 0; x < W; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            if (dx * dx + dy * dy <= rad * rad) set(x, y);
        }
    }
    // grid: horizontal lines at depth d = n - phase rushing toward you, verticals fanning out
    cv[SY_HORIZON] = 0xFFFFFFFFu;
    float gphase = (float)(f % 16) / 16.0f;
    int   last   = H + 10;
    for (int n = 1; n < 40; n++) {
        float d = n - gphase;
        if (d <= 0.35f) continue;
        int y = SY_HORIZON + (int)(26.0f / d + 0.5f);
        if (y > SY_HORIZON + 3 && y < H && last - y >= 3) cv[y] = 0xFFFFFFFFu, last = y;
    }
    for (int i = -4; i <= 4; i++) {
        float bx = 15.5f + i * 11.0f;
        for (int y = SY_HORIZON + 4; y < H; y++) {
            float t = (float)(y - SY_HORIZON) / (H - 1 - SY_HORIZON);
            float x = 15.5f + (bx - 15.5f) * t + 0.5f;
            set(x < 0 ? -1 : (int)x, y);
        }
    }
}

// ---------------------------------------------------------------- 4: neon sign

static void screen_neon(const idle_in_t *in) {
    static const uint8_t lit[7] = {0, 1, 1, 1, 1, 1, 1};
    const uint8_t       *st     = lit;
    if (!in->rest) {
        uint32_t f = in->t / FRAME_MS, n_in = 0, n_loop = 0;
        for (unsigned i = 0; i < sizeof(neon_intro) / 7; i++) n_in += neon_intro[i][0];
        for (unsigned i = 0; i < sizeof(neon_loop) / 7; i++) n_loop += neon_loop[i][0];
        const uint8_t(*tab)[7] = neon_intro;
        unsigned n             = sizeof(neon_intro) / 7;
        if (f >= n_in) f = (f - n_in) % n_loop, tab = neon_loop, n = sizeof(neon_loop) / 7; // power-on plays once
        for (unsigned i = 0; i < n; i++) {
            if (f < tab[i][0]) {
                st = tab[i];
                break;
            }
            f -= tab[i][0];
        }
    }
    memset(cv, 0, sizeof(cv));
    for (int r = 0; r < H; r++) {
        if (st[1] == 1) cv[r] |= neon_border[r];
        if (st[1] == 2) cv[r] |= neon_border[r] & checker(r);
    }
    for (int k = 0; k < 5; k++)
        for (int r = neon_bands[k][0]; r <= neon_bands[k][1]; r++) {
            if (st[2 + k] == 1) cv[r] |= neon_chars[r];
            if (st[2 + k] == 2) cv[r] |= neon_chars[r] & checker(r);
        }
}

// ---------------------------------------------------------------- 5: katakana rain

#define RN_COLS 5
#define RN_PITCH 6
#define RN_ROWS ((H + RN_PITCH - 1) / RN_PITCH)
#define RN_DROPS 6
#define RN_LOOP 190                  // frames
#define RN_RES_A 60                  // name starts locking in
#define RN_RES_B 92                  // rain fully thinned
#define RN_HOLD_END 140              // name starts dripping away
#define RN_DRIP_END 168              // rain back to full
#define RN_NAME_OFF -12              // name rows shifted up to centre it
static const uint8_t rn_cols[RN_COLS] = {1, 7, 13, 19, 25};

typedef struct {
    int8_t  row, len;
    uint8_t every, tick;
    bool    live;
} drop_t;
static drop_t   drops[RN_COLS][RN_DROPS];
static uint8_t  rn_cell[RN_COLS][RN_ROWS];
static uint32_t rn_f    = 0; // frames simulated
static bool     rn_init = false;

static int rn_density256(int ph) { // how much rain, 0..256
    if (ph < RN_RES_A) return 256;
    if (ph < RN_RES_B + 4) {
        int v = 256 - (ph - RN_RES_A) * 256 / (RN_RES_B + 4 - RN_RES_A);
        return v < 31 ? 31 : v;
    }
    if (ph < RN_HOLD_END) return 31;
    if (ph < RN_DRIP_END) return 31 + 225 * (ph - RN_HOLD_END) / (RN_DRIP_END - RN_HOLD_END);
    return 256;
}

static void rn_spawn(drop_t *d, int row) {
    static const uint8_t speeds[5] = {1, 1, 2, 2, 3};
    d->live = true, d->row = (int8_t)row, d->every = speeds[rnd() % 5], d->len = (int8_t)rnd_range(8, 18), d->tick = 0;
}

static void rn_step(uint32_t f) {
    int dens = rn_density256((int)(f % RN_LOOP));
    for (int i = 0; i < RN_COLS; i++) {
        int newest = 99;
        for (int k = 0; k < RN_DROPS; k++) {
            drop_t *d = &drops[i][k];
            if (!d->live) continue;
            if (++d->tick >= d->every) d->tick = 0, d->row++;
            if (d->row - d->len > RN_ROWS) d->live = false;
            else if (d->row < newest) newest = d->row;
        }
        if (newest > rnd_range(2, 7) && (int)(rnd() % 256) < dens * 6 / 10 + 8)
            for (int k = 0; k < RN_DROPS; k++)
                if (!drops[i][k].live) {
                    rn_spawn(&drops[i][k], -rnd_range(0, 12));
                    break;
                }
        for (int r = 0; r < RN_ROWS; r++)
            if (rnd() % 100 < 4) rn_cell[i][r] = (uint8_t)(rnd() % 13);
    }
}

static int rn_lock(int c, int r) { return RN_RES_A + r * 17 / 100 + (int)(hash((uint32_t)(r * 32 + c)) % 10); }
static int rn_unlock(int c, int r) { return RN_HOLD_END + (int)(hash((uint32_t)(r * 32 + c) ^ 0xABCD) % 15) + (127 - r) * 4 / 100; }

static void screen_rain(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    if (in->rest) { // calm: just the name
        for (int r = 33; r <= 117; r++) cv[r + RN_NAME_OFF] |= logo[r];
        return;
    }
    uint32_t f = in->t / FRAME_MS + RN_LOOP; // +LOOP: start with rain already falling
    if (!rn_init || f < rn_f) {              // (re)start: warm up one loop
        memset(drops, 0, sizeof(drops));
        for (int i = 0; i < RN_COLS; i++)
            for (int r = 0; r < RN_ROWS; r++) rn_cell[i][r] = (uint8_t)(rnd() % 13);
        for (int i = 0; i < RN_COLS; i++) rn_spawn(&drops[i][0], rnd_range(-10, RN_ROWS)), rn_spawn(&drops[i][1], rnd_range(-10, RN_ROWS));
        rn_f = 0, rn_init = true;
    }
    if (f - rn_f > RN_LOOP) rn_f = f - RN_LOOP; // back from a long rest: don't replay all of it
    while (rn_f < f) rn_step(rn_f++);

    int ph = (int)(f % RN_LOOP), dens = rn_density256(ph);
    for (int i = 0; i < RN_COLS; i++) {
        uint8_t lvl[RN_ROWS] = {0};
        for (int k = 0; k < RN_DROPS; k++) {
            drop_t *d = &drops[i][k];
            if (!d->live) continue;
            for (int j = 0; j < d->len; j++) {
                int r = d->row - j;
                if (r < 0 || r >= RN_ROWS) continue;
                int v = j == 0 ? 16 : 15 * (d->len - j + 1) * (d->len - j + 1) / (d->len * d->len); // fading tail
                if (v > lvl[r]) lvl[r] = (uint8_t)v;
            }
        }
        for (int r = 0; r < RN_ROWS; r++) {
            int level = lvl[r] < 16 ? lvl[r] * dens / 256 : (dens > 128 ? 16 : 16 * dens * 2 / 256);
            if (level <= 0) continue;
            const uint8_t *g = rain_glyphs[rn_cell[i][r]];
            for (int gy = 0; gy < 5; gy++) {
                int y = r * RN_PITCH + gy;
                if (y >= H) break;
                uint32_t m = sh(g[gy], rn_cols[i]);
                if (level < 16) m &= dither_mask(y, level);
                cv[y] |= m;
            }
        }
    }
    // the name: locked pixels (with a halo that keeps the rain off them), hit flashes, drips
    static uint32_t shown[H];
    memset(shown, 0, sizeof(shown));
    for (int r = 33; r <= 117; r++)
        for (int c = 0; c < W; c++) {
            if (!(logo[r] >> c & 1)) continue;
            int rr = r + RN_NAME_OFF, lk = rn_lock(c, rr), ul = rn_unlock(c, rr);
            if (ph >= lk && ph < ul) shown[rr] |= 1u << c;
            if (ph == lk) set(c, rr - 1), set(c, rr - 2);
            int dt = ph - ul;
            if (dt >= 0 && dt < 12) {
                int y = rr + dt * (dt + 1) / 2;
                if (y < H && bayer(c, y) < 16 - dt) set(c, y);
            }
        }
    for (int r = 0; r < H; r++) {
        uint32_t m = shown[r] | (r > 0 ? shown[r - 1] : 0) | (r < H - 1 ? shown[r + 1] : 0);
        cv[r] &= ~(m | m << 1 | m >> 1);
    }
    for (int r = 0; r < H; r++) cv[r] |= shown[r];
}

// ---------------------------------------------------------------- 6: hanko seal

static void hanko_scaled(int s100, int dither) { // seal zoomed about (16, 64), dithered
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sx = 16 + ((x - 16) * 100 * 2 / s100 + ((x >= 16) ? 1 : -1)) / 2;
            int sy = 64 + ((y - 64) * 100 * 2 / s100 + ((y >= 64) ? 1 : -1)) / 2;
            if (sx >= 0 && sx < W && sy >= 0 && sy < H && (hanko_seal[sy] >> sx & 1) && bayer(x, y) < dither) set(x, y);
        }
}

#define HK_STAMP 35  // frames: blank paper, the seal comes down, shake, ink settles
#define HK_HOLD 150  // frames the finished seal holds (7.5 s)
#define HK_GLITCH 12 // frames it takes to glitch apart before the next stamp

// The seal tearing apart like a bad signal: bands of rows slip sideways, more and more
// drop out, and it thins to nothing. g = 0..HK_GLITCH-1.
static void hanko_glitch(int g) {
    int max_d = 1 + g / 2, drop = g * 6; // drop: % of bands missing
    for (int r = 0, band = 0; r < H; band++) {
        uint32_t h  = hash((uint32_t)(band * 977 + g * 131 + 7));
        int      bh = 2 + (int)(h % 7), d = (int)(h >> 8) % (2 * max_d + 1) - max_d;
        bool     gone = (int)((h >> 16) % 100) < drop;
        for (int k = 0; k < bh && r < H; k++, r++) {
            cv[r] = gone ? 0 : sh(hanko_seal[r], d);
            if (g >= HK_GLITCH - 4) cv[r] &= dither_mask(r, 16 - (g - (HK_GLITCH - 4) + 1) * 4); // fading out
        }
    }
}

static void screen_hanko(const idle_in_t *in) {
    static const uint8_t desc[4][2]  = {{135, 2}, {122, 4}, {112, 6}, {105, 9}};
    static const int8_t  shake[5][2] = {{1, 2}, {-1, -1}, {1, 1}, {0, -1}, {0, 0}};
    memset(cv, 0, sizeof(cv));
    // stamp, hold, glitch apart, repeat; holds still on the finished seal when resting
    int f = in->rest ? HK_STAMP : (int)((in->t / FRAME_MS) % (HK_STAMP + HK_HOLD + HK_GLITCH));
    if (f >= HK_STAMP + HK_HOLD) {
        hanko_glitch(f - HK_STAMP - HK_HOLD);
        return;
    }
    if (f < 14) return; // a moment of blank paper
    f -= 14;
    if (f < 4) { // the seal comes down
        hanko_scaled(desc[f][0], desc[f][1]);
        return;
    }
    f -= 4;
    if (f < 5) { // impact: shake, with blotches missing
        for (int r = 0; r < H; r++) {
            int sr = r - shake[f][1];
            if (sr >= 0 && sr < H) cv[r] = sh(hanko_seal[sr] & ~hanko_holes[sr], shake[f][0]);
        }
        return;
    }
    f -= 5;
    int settle = f < 12 ? f : 12; // ink settles: missing pixels fill in over 0.6 s
    for (int r = 0; r < H; r++) {
        uint32_t holes = hanko_holes[r];
        for (int c = 0; c < W; c++)
            if ((holes >> c & 1) && (int)(hash((uint32_t)(r * 32 + c)) % 12) < settle) holes &= ~(1u << c);
        cv[r] = hanko_seal[r] & ~holes;
    }
}

// ---------------------------------------------------------------- 7: typing-reactive

#define RX_VU_C0 28
#define RX_VU_C1 30
#define RX_VU_TOP 34
#define RX_VU_BOT 120

static void screen_reactive(const idle_in_t *in) {
    static int16_t energy = 0, peak = 0, kick = 0; // x256
    static int16_t hist[8];
    static uint8_t peak_hold = 0;
    int            press = in->key ? 1 : 0, wpm = in->wpm;
    if (in->rest) energy = peak = kick = 0, memset(hist, 0, sizeof(hist));

    energy = (int16_t)(energy * 80 / 100 + press * 90);
    int lvl = energy > 256 ? 256 : energy;
    if (lvl >= peak) peak = (int16_t)lvl, peak_hold = 12;
    else if (peak_hold) peak_hold--;
    else peak = (int16_t)(peak > 8 ? peak - 8 : 0);
    kick = (int16_t)(kick * 55 / 100 + press * (256 + wpm * 256 / 60));
    memmove(hist + 1, hist, sizeof(hist) - sizeof(hist[0]));
    hist[0] = kick;

    memset(cv, 0, sizeof(cv));
    int n_echo = (wpm + 15) / 30;
    if (n_echo > 3) n_echo = 3;
    uint32_t name_mask = span(0, RX_VU_C0 - 2);
    for (int k = n_echo; k >= 1; k--) { // echoes: left edges, lagging behind the kicks
        int off = (hist[k * 2 > 7 ? 7 : k * 2] + 128) / 256 - 3 * k;
        for (int r = 33; r < H; r++) cv[r] |= sh(logo[r] & ~(logo[r] << 1), off) & span(0, W - 1);
    }
    int off0 = (hist[0] + 128) / 256;
    for (int r = 33; r < H; r++) {
        uint32_t v = sh(logo[r], off0);
        cv[r] &= ~((v | v << 1 | v >> 1) & name_mask);
        cv[r] |= v & name_mask;
    }
    int jit = (press && wpm > 70) ? ((rnd() & 1) ? 1 : -1) : 0;
    draw_face(jit);
    face_draw(in, wpm > 100 ? EYE_HAPPY : -1, jit);

    int span_r = RX_VU_BOT - RX_VU_TOP, top = RX_VU_BOT - lvl * span_r / 256;
    for (int r = top; r <= RX_VU_BOT; r++)
        if ((RX_VU_BOT - r) % 4 != 3) cv[r] |= span(RX_VU_C0, RX_VU_C1);
    if (peak > 5) cv[RX_VU_BOT - peak * span_r / 256] |= span(RX_VU_C0, RX_VU_C1);
}

// ---------------------------------------------------------------- shared: sine, small glyphs

static const int8_t sin_q[65] = {0, 3, 6, 9, 12, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46, 49, 51, 54, 57, 60, 63, 65, 68, 71, 73, 76, 78, 81, 83, 85, 88, 90, 92, 94, 96, 98, 100, 102, 104, 106, 107, 109, 111, 112, 113, 115, 116, 117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127, 127};

static float fsin(float x) { // sine from a 256-step table; plenty for 32x128 pixels
    int a = (int)(x * 40.743665f);  // 256 / 2pi
    a &= 255;
    int q = a >> 6, i = a & 63;
    int v = (q & 1) ? sin_q[64 - i] : sin_q[i];
    return (q & 2 ? -v : v) / 127.0f;
}
static float fcos(float x) { return fsin(x + 1.5707963f); }

// Whole-number sine: angles 1024 per turn, result Q12. Use this (not fsin) in new screens.
static const int16_t sin12[257] = {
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
static int isin12(int a) {
    a &= 1023;
    int q = a >> 8, i = a & 255, v = (q & 1) ? sin12[256 - i] : sin12[i];
    return (q & 2) ? -v : v;
}
static int icos12(int a) { return isin12(a + 256); }
static int ease12(int t) {
    int64_t x = t < 0 ? 0 : t > 4096 ? 4096 : t;
    return (int)(x * x * (3 * 4096 - 2 * x) >> 24);
}


static void glyph16(const uint16_t *rows, int h, int top, int left, bool on) {
    for (int y = 0; y < h; y++) {
        int r = top + y;
        if (r < 0 || r >= H) continue;
        uint32_t m = sh(rows[y], left);
        if (on) cv[r] |= m;
        else cv[r] &= ~m;
    }
}

static int kana_column(int top, int left) { // ランドルフ in 7px kana, stacked; returns the row after
    for (int i = 0; i < 5; i++) {
        glyph16(kana7[i], kana7_wh[i][1], top, left + (7 - kana7_wh[i][0]) / 2, true);
        top += kana7_wh[i][1] + 2;
    }
    return top;
}

static float frnd(void) { return (rnd() & 0xFFFF) / 65536.0f; }

// ---------------------------------------------------------------- 8: cassette

static void cassette_reel(int cy, float amt, uint32_t f) {
    float rad = 2.5f + amt * 2.4f;
    for (int a = 0; a < 360; a += 10) {
        float rr = a * 0.0174533f;
        set((int)(20.5f + rad * fcos(rr)), (int)(cy + rad * fsin(rr) + 0.5f));
    }
    float spin = f * (0.45f + 0.4f * (1 - amt));
    for (int k = 0; k < 3; k++) {
        float ang = spin + k * 2.094f;
        set((int)(20.5f + 1.6f * fcos(ang)), (int)(cy + 1.6f * fsin(ang) + 0.5f));
    }
    set(20, cy);
}

static void screen_cassette(const idle_in_t *in) {
    const int T = 4, B = 123;
    uint32_t  f = in->rest ? 0 : (in->t / FRAME_MS) % 280;
    memset(cv, 0, sizeof(cv));
    for (int r = T + 2; r <= B - 2; r++) set(1, r), set(30, r); // shell with rounded corners
    for (int c = 3; c <= 28; c++) set(c, T), set(c, B);
    set(2, T + 1), set(29, T + 1), set(2, B - 1), set(29, B - 1);
    for (int c = 4; c <= 27; c++) set(c, T + 4), set(c, B - 14); // label
    for (int r = T + 4; r <= B - 14; r++) set(4, r), set(27, r);
    kana_column(T + 8, 6);
    int side = (f % 280) < 140 ? 0 : 1;
    glyph16(side_ab[side], side_ab_wh[side][1], 66, 7, true);
    for (int r = T + 8; r <= B - 18; r++) set(15, r), set(25, r); // tape window
    for (int c = 15; c <= 25; c++) set(c, T + 8), set(c, B - 18);
    float prog = (f % 140) / 140.0f;
    cassette_reel(30, 1 - prog, f), cassette_reel(88, prog, f);
    int y0 = (int)(30 + 2.5f + (1 - prog) * 2.4f), y1 = (int)(88 - 2.5f - prog * 2.4f);
    for (int r = y0; r < y1; r++) set(23 + ((r + (int)f) % 6 == 0), r); // tape running between the reels
    set(8, B - 7), set(23, B - 7);
    for (int c = 12; c <= 19; c++) set(c, B - 5);
    int g = (int)(f % 140) - 132; // end of a side: squash flat with slips, flip over
    if (!in->rest && f >= 132 && g >= 0 && g < 16) {
        static uint32_t keep[H];
        memcpy(keep, cv, sizeof(cv));
        float sq = (g < 8 ? 8 - g : g - 8) / 8.0f;
        if (sq < 0.06f) sq = 0.06f;
        for (int r = 0; r < H; r++) {
            int sr = (int)(64 + (r - 64) / sq);
            int d  = (g % 2) ? (int)(hash((uint32_t)(f * 131 + r)) % 7) - 3 : 0;
            cv[r]  = (sr >= 0 && sr < H) ? sh(keep[sr], d) : 0;
        }
    }
}

// ---------------------------------------------------------------- 9: Chiikawa's day

static void screen_day(const idle_in_t *in) {
    static const int8_t wave_up[4][2] = {{22, 19}, {23, 18}, {24, 17}, {24, 16}}, wave_dn[4][2] = {{22, 19}, {23, 18}, {25, 17}, {26, 17}};
    int f = in->rest ? 120 : (int)((in->t / FRAME_MS) % 300);
    memset(cv, 0, sizeof(cv));
    for (int r = 33; r <= 118; r++) cv[r - 31] |= logo[r]; // name at the top
    for (int c = 0; c < W; c++)
        if (c % 3 != 2) set(c, 124); // ground

    uint32_t body[29]; // the drawing: logo rows 2..30, columns 3..28 -> grid columns 0..25
    for (int r = 0; r < 29; r++) body[r] = logo[r + 2] >> 3;
    const uint32_t eyes_m = span(7, 10) | span(15, 18);
    float          x;
    bool           walking;
    if (f < 45) x = -26 + f * 28 / 45.0f, walking = true;
    else if (f < 255) x = 2, walking = false;
    else x = 2 + (f - 255) * 30 / 45.0f, walking = true;
    int bob = 0;
    if (walking) { // waddle: one foot lifts at a time
        int      step = (f / 4) % 2;
        uint32_t m    = step ? span(0, 10) : span(15, 25);
        bob           = step;
        for (int r = 26; r < 29; r++) body[r - 1] |= body[r] & m, body[r] &= ~m;
    }
    bool shut = in->rest || (((f >= 60 && f < 95) || (f >= 160 && f < 175) || (f >= 230 && f < 255)) && f % 30 < 2); // blinks
    if (!in->rest && f >= 95 && f < 160) // looks up at the shooting star
        for (int r = 9; r <= 12; r++) body[r - 1] |= body[r] & eyes_m, body[r] &= ~eyes_m;
    if (shut) {
        for (int r = 9; r <= 12; r++) body[r] &= ~eyes_m;
        body[12] |= eyes_m;
    }
    if (!in->rest && f >= 175 && f < 230) { // waves
        body[20] &= ~(1u << 21), body[21] &= ~(1u << 21);
        const int8_t(*w)[2] = (f / 5) % 2 ? wave_up : wave_dn;
        for (int i = 0; i < 4; i++) body[w[i][1]] |= 1u << w[i][0];
    }
    int top = 124 - 29 - bob;
    for (int r = 0; r < 29; r++) cv[top + r] |= sh(body[r], (int)(x < 0 ? x - 0.999f : x));
    if (!in->rest && f >= 90 && f < 160) { // shooting star
        float sx = 36 - (f - 90) * 0.7f, sy = 2 + (f - 90) * 0.35f;
        set((int)sx, (int)sy - 1), set((int)sx - 1, (int)sy), set((int)sx, (int)sy), set((int)sx + 1, (int)sy), set((int)sx, (int)sy + 1);
        for (int k = 1; k < 7; k++) set((int)(sx + k * 1.3f), (int)(sy - k * 0.6f));
    }
}

// ---------------------------------------------------------------- 10: sakura fall

#define SK_MAX 90
typedef struct {
    float   x, y, ph;
    uint8_t kind;
} petal_t;
static petal_t  petals[SK_MAX];
static uint8_t  sk_n = 0, pile[W];
static uint32_t sk_f = 0;
static bool     sk_init = false;

static void sk_add(float x, float y) {
    if (sk_n < SK_MAX) petals[sk_n++] = (petal_t){x, y, frnd() * 6.28f, (uint8_t)(rnd() % 4)};
}

static void sk_step(uint32_t f) {
    int  ph   = (int)(f % 240);
    bool gust = ph >= 170 && ph < 200;
    if (ph % 3 == 0 && !gust) sk_add(frnd() * 31, -2);
    for (int i = 0; i < sk_n; i++) {
        petal_t *p = &petals[i];
        p->y += 0.55f, p->ph += 0.15f;
        p->x += fsin(p->ph) * 0.4f + (gust ? 1.8f : 0);
    }
    for (int i = 0; i < sk_n;) {
        petal_t *p = &petals[i];
        int      c = (int)p->x;
        bool     drop = gust && p->x > W + 2;
        if (!drop && c >= 0 && c < W && p->y >= H - 1 - pile[c]) { // lands on the pile
            if (pile[c] < 14) pile[c]++;
            if (c > 0 && pile[c - 1] < pile[c] - 2) pile[c - 1] = pile[c] - 2;
            if (c < W - 1 && pile[c + 1] < pile[c] - 2) pile[c + 1] = pile[c] - 2;
            drop = true;
        }
        if (drop) petals[i] = petals[--sk_n];
        else i++;
    }
    if (gust) { // the pile blows away, left to right
        for (int c = 0; c < W; c++)
            if ((ph - 170) * 2 > c && pile[c]) pile[c]--;
        for (int k = 0; k < 6; k++) sk_add(frnd() * 31, H - 1 - frnd() * 8);
    }
}

static void screen_sakura(const idle_in_t *in) {
    static const int8_t shapes[4][3][2] = {{{0, 0}, {1, 0}, {0, 1}}, {{0, 0}, {1, 1}, {1, 1}}, {{1, 0}, {0, 1}, {1, 1}}, {{0, 0}, {1, 0}, {1, 0}}};
    uint32_t            f = in->t / FRAME_MS;
    if (!sk_init || f < sk_f) sk_n = 0, memset(pile, 0, sizeof(pile)), sk_f = 0, sk_init = true;
    if (!in->rest) {
        if (f - sk_f > 240) sk_f = f - 240;
        while (sk_f < f) sk_step(sk_f++);
    }
    memset(cv, 0, sizeof(cv));
    for (int r = 33; r <= 118; r++) cv[r - 16] |= logo[r];
    if (!in->rest)
        for (int i = 0; i < sk_n; i++)
            for (int k = 0; k < 3; k++) set((int)petals[i].x + shapes[petals[i].kind][k][0], (int)petals[i].y + shapes[petals[i].kind][k][1]);
    for (int c = 0; c < W; c++)
        for (int k = 0; k < pile[c]; k++)
            if (bayer(c, H - 1 - k) < 12 - k / 2) set(c, H - 1 - k);
}

// ---------------------------------------------------------------- 11: lava lamp

static void screen_lava(const idle_in_t *in) {
    static const float blobs[4][5] = {{16, 20, 7, 0.9f, 0}, {10, 60, 6, 0.6f, 1.5f}, {22, 100, 8, 0.75f, 3.0f}, {14, 120, 5, 1.1f, 4.2f}};
    float t = in->rest ? 0 : (in->t / FRAME_MS) / 20.0f;
    int   bx[4], by[4], r2[4];
    for (int i = 0; i < 4; i++) {
        float y = blobs[i][1] - t * 9 * blobs[i][3];
        y -= 150.0f * (float)(int)(y / 150.0f);
        if (y < 0) y += 150;
        bx[i] = (int)(blobs[i][0] + 6 * fsin(t * blobs[i][3] + blobs[i][4]));
        by[i] = (int)y - 11;
        r2[i] = (int)(blobs[i][2] * blobs[i][2] * 256);
    }
    memset(cv, 0, sizeof(cv));
    for (int r = 0; r < H; r++) {
        uint32_t name = (r >= 21 && r <= 106) ? logo[r + 12] : 0;
        uint32_t halo = 0; // only rows 20..107, so the logo is never read past its end (that crashed the right half)
        if (r >= 20 && r <= 107) halo = name | (r >= 22 ? logo[r + 11] : 0) | (r <= 105 ? logo[r + 13] : 0);
        halo |= halo << 1 | halo >> 1;
        for (int c = 0; c < W; c++) {
            int v = 0;
            for (int i = 0; i < 4; i++) {
                int dx = c - bx[i], dy = r - by[i];
                v += r2[i] / (dx * dx + dy * dy + 1);
            }
            bool inside = v > 256, on = inside || (v > 192 && bayer(c, r) < 6);
            bool in_name = name >> c & 1;
            if (halo >> c & 1) on = in_name ? !inside : inside; // the name shows through the wax, reversed
            if (on) cv[r] |= 1u << c;
        }
    }
    for (int r = 0; r < H; r++) cv[r] |= 1u | 1u << 31; // glass
}

// ---------------------------------------------------------------- 12: oscilloscope

static uint8_t  sc_pts[1200][2];
static uint16_t sc_n = 0;

static void screen_scope(const idle_in_t *in) {
    if (!sc_n) // the name's pixels, top to bottom: where the trace ends up
        for (int r = 33; r <= 118 && sc_n < 1200; r++)
            for (int c = 0; c < W && sc_n < 1200; c++)
                if (logo[r] >> c & 1) sc_pts[sc_n][0] = (uint8_t)c, sc_pts[sc_n][1] = (uint8_t)(r - 12), sc_n++;
    int   f = in->rest ? 140 : (int)((in->t / FRAME_MS) % 240);
    float m = 0;
    if (f >= 80 && f < 110) m = (f - 80) / 30.0f;
    else if (f >= 110 && f < 170) m = 1;
    else if (f >= 170 && f < 200) m = 1 - (f - 170) / 30.0f;
    m = m * m * (3 - 2 * m);
    memset(cv, 0, sizeof(cv));
    for (int r = 0; r < H; r += 16)
        for (int c = 0; c < W; c += 4) set(c, r); // graticule
    for (int r = 0; r < H; r += 4) set(16, r);
    float b = 2 + 0.002f * f;
    for (int i = 0; i < sc_n; i++) {
        float s = i * 6.2831853f / sc_n;
        float lx = 15.5f + 13 * fsin(3 * s + f * 0.05f), ly = 64 + 58 * fsin(b * s);
        set((int)(lx + (sc_pts[i][0] - lx) * m + 0.5f), (int)(ly + (sc_pts[i][1] - ly) * m + 0.5f));
    }
    if (m < 0.95f) // bright beam head
        for (int k = 0; k < 8; k++) {
            float s = ((f * 7 - k * 3) % sc_n) * 6.2831853f / sc_n;
            set((int)(15.5f + 13 * fsin(3 * s + f * 0.05f) + 0.5f) + (k == 0), (int)(64 + 58 * fsin(b * s) + 0.5f));
        }
}

// ---------------------------------------------------------------- 13: pachinko

#define PK_BALLS 8
#define PK_JACK 2
#define PK_ROUND 340 // longest a round can run (17 s); a result usually ends it sooner
#define PK_REACH 120 // round phase when the "reach" ball is launched
#define PK_SHOW 60   // frames the result shows
typedef struct {
    float x, y, vx, vy;
    bool  reach, live;
} ball_t;
enum { PK_NONE, PK_WIN, PK_MISS };
static ball_t        pk_balls[PK_BALLS];
static uint8_t       pk_result = PK_NONE; // what the round ended in
static int           pk_result_at;
static bool          pk_will_win; // decided when the reach ball launches
static int           pk_f = 0;            // frame within the round
static uint32_t      pk_last_t = 0;
static bool          pk_held = false;     // result done: frozen until the ID card has been and gone
static bool          pk_card = false;     // asks for the ID card (read by idle_wants_card)
static const uint8_t pk_walls[6] = {0, 6, 12, 19, 25, 31};

static bool pk_pin(int c, int r) {
    if (r < 26 || r > 97 || (r - 26) % 8) return false;
    int i = (r - 26) / 8, c0 = 4 + (i % 2) * 4;
    return c >= c0 && c < 30 && (c - c0) % 8 == 0;
}

static void pk_reset(void) { memset(pk_balls, 0, sizeof(pk_balls)), pk_result = PK_NONE; }

static void pk_launch(bool reach) {
    for (int i = 0; i < PK_BALLS; i++)
        if (!pk_balls[i].live) {
            pk_balls[i] = (ball_t){12 + frnd() * 8, 14, frnd() * 0.6f - 0.3f, 0, reach, true};
            return;
        }
}

static void pk_new_round(void) { pk_reset(), pk_f = 0, pk_held = false, pk_card = false; }

static void pk_step(int ph) {
    if (pk_result == PK_NONE) {
        if (ph == PK_REACH) pk_will_win = (rnd() >> 16) % 4 == 0, pk_launch(true); // 1 in 4 reach balls win
        else if (ph % 18 == 0 && ph < PK_REACH) pk_launch(false);
    }
    for (int i = 0; i < PK_BALLS; i++) {
        ball_t *b = &pk_balls[i];
        if (!b->live) continue;
        b->vy = b->vy + 0.1f > 1.2f ? 1.2f : b->vy + 0.1f;
        b->x += b->vx, b->y += b->vy;
        for (int r = 26; r <= 97; r += 8) // bounce off pins
            for (int c = 0; c < W; c++)
                if (pk_pin(c, r) && b->vy > 0 && b->x + 0.5f - c < 1.5f && c - b->x - 0.5f < 1.5f && b->y + 0.5f - r < 1.5f && r - b->y - 0.5f < 1.5f) {
                    int d = b->reach ? (b->x < 15 ? 1 : -1) : ((rnd() & 1) ? 1 : -1); // the reach ball heads for the middle
                    b->vx = d * (0.35f + frnd() * 0.25f), b->vy = -0.35f;
                }
        if (b->x < 1) b->x = 1, b->vx = b->vx < 0 ? -b->vx : b->vx;
        if (b->x > 29) b->x = 29, b->vx = b->vx > 0 ? -b->vx : b->vx;
        if (b->reach && b->y > 98) { // into the jackpot slot... or clips the wall and drops next to it
            float target = pk_will_win ? 15 : (b->x < 15.5f ? 9 : 21);
            if (!pk_will_win && b->y < 103) target = 15; // looks like it's going in
            b->x += (target - b->x) * 0.3f, b->vx = 0;
        }
        if (b->y > 104) b->vx = 0; // in a slot: stays in its lane
        if (b->y > 120) {
            bool jack = b->x > pk_walls[PK_JACK] && b->x < pk_walls[PK_JACK + 1];
            if (!b->reach && jack && (rnd() >> 16) % 12) jack = false; // a stray ball in the slot only wins 1 time in 12
            if (pk_result == PK_NONE && (jack || b->reach)) pk_result = jack ? PK_WIN : PK_MISS, pk_result_at = ph;
            b->live = false;
        }
    }
    if (pk_result == PK_WIN && ph - pk_result_at >= PK_SHOW - 1) pk_held = true, pk_card = true; // 大当り played: the ID card's turn
}

static void screen_pachinko(const idle_in_t *in) {
    // One step per frame drawn (not by the clock), so it pauses while the ID card is up.
    if (in->t < pk_last_t || in->rest) pk_new_round(); // screen just shown, or resting: fresh round
    pk_last_t = in->t;
    if (!in->rest && !pk_held) {
        pk_step(pk_f);
        bool missed = pk_result == PK_MISS && pk_f - pk_result_at >= PK_SHOW - 1; // 残念: straight on to the next round
        if (++pk_f >= PK_ROUND || missed) pk_new_round();                             // (or a round that never got a result)
    }
    int      ph = pk_held ? pk_result_at + PK_SHOW - 1 : pk_f;
    uint32_t f  = in->t / FRAME_MS;
    memset(cv, 0, sizeof(cv));
    for (int i = 0, x = 1; i < 5; x += kana7_wh[i][0], i++) glyph16(kana7[i], kana7_wh[i][1], 3, x, true); // title
    for (int r = 26; r <= 97; r += 8)
        for (int c = 0; c < W; c++)
            if (pk_pin(c, r)) set(c, r);
    for (int r = 104; r < 124; r++)
        for (int k = 0; k < 6; k++) set(pk_walls[k], r);
    cv[124] = 0xFFFFFFFFu;
    if (!in->rest && !pk_held && (f / 5) % 2) cv[121] |= span(pk_walls[PK_JACK] + 2, pk_walls[PK_JACK + 1] - 2); // jackpot slot blinks
    for (int i = 0; i < PK_BALLS; i++)
        if (pk_balls[i].live) {
            int bx = (int)pk_balls[i].x, by = (int)pk_balls[i].y;
            set(bx, by), set(bx + 1, by), set(bx, by + 1), set(bx + 1, by + 1);
        }
    if (in->rest || pk_result == PK_NONE) return;
    int g = ph - pk_result_at;
    if (pk_result == PK_WIN) { // 大当り! the whole screen flashes
        bool inv = g % 6 < 3;
        if (inv)
            for (int r = 0; r < H; r++) cv[r] = ~cv[r];
        for (int i = 0, y = 34; i < 3; y += oatari_wh[i][1] + 6, i++) {
            int w = oatari_wh[i][0], h = oatari_wh[i][1], left = 16 - w / 2;
            for (int r = y - 2; r < y + h + 2; r++) {
                if (inv) cv[r] |= span(left - 2, left + w + 1);
                else cv[r] &= ~span(left - 2, left + w + 1);
            }
            glyph16(oatari[i], h, y, left, !inv);
        }
    } else { // 残念: the board dims and the words sag down a little
        for (int r = 0; r < H; r++) cv[r] &= checker(r);
        int sag = g < 20 ? g / 4 : 5;
        for (int i = 0, y = 40 + sag; i < 2; y += zannen_wh[i][1] + 6, i++) {
            int w = zannen_wh[i][0], h = zannen_wh[i][1], left = 16 - w / 2;
            for (int r = y - 3; r < y + h + 3; r++) cv[r] &= ~span(left - 3, left + w + 2);
            for (int c = left - 3; c <= left + w + 2; c++) set(c, y - 3), set(c, y + h + 2); // box
            for (int r = y - 3; r <= y + h + 2; r++) set(left - 3, r), set(left + w + 2, r);
            glyph16(zannen[i], h, y, left, true);
        }
    }
}

// ---------------------------------------------------------------- 14: six stars

static void kana7_row(int top, int overlap, bool on) { // ランドルフ in 7px kana across the screen
    int w = 0;
    for (int i = 0; i < 5; i++) w += kana7_wh[i][0] - overlap;
    for (int i = 0, x = 16 - (w + overlap) / 2; i < 5; x += kana7_wh[i][0] - overlap, i++) glyph16(kana7[i], kana7_wh[i][1], top, x, on);
}

static void screen_wanted(const idle_in_t *in) {
    int f = in->rest ? 259 : (int)((in->t / FRAME_MS) % 260);
    int heat = f < 120 ? (f / 18 + 1 > 6 ? 6 : f / 18 + 1) : f < 170 ? 6 : 6 - (f - 170) / 14; // stars climb, flash, drain
    if (heat < 0) heat = 0;
    memset(cv, 0, sizeof(cv));
    if (heat) { // police light bar: left and right double-flash in turn
        int  ph = f % 12;
        bool lit[2] = {ph == 0 || ph == 2, ph == 6 || ph == 8};
        for (int side = 0; side < 2; side++) {
            int c0 = side ? 17 : 2, c1 = side ? 29 : 14;
            for (int r = 3; r <= 8; r++) cv[r] |= (lit[side] || r == 3 || r == 8) ? span(c0, c1) : (1u << c0 | 1u << c1);
        }
        cv[5] |= span(15, 16), cv[6] |= span(15, 16);
    }
    for (int i = 0; i < 6; i++) { // six stars down the middle
        bool lit = i < heat && !(f >= 120 && f < 170 && (f / 4) % 2);
        glyph16(lit ? star_fill : star_line, 13, 20 + i * 13 - 6, 10, true);
    }
    kana7_row(114, 1, true);
    if (heat >= 4) { // headlight glare sweeping across
        int pos = (f * 6) % 220 - 40;
        for (int r = 0; r < H; r++)
            for (int c = 0; c < W; c++) {
                int d = pos - (r - c);
                if (d >= 0 && d < 3 && bayer(c, r) < 4) set(c, r);
            }
    }
}

// ---------------------------------------------------------------- 15: mission passed / wasted

static void rows32(const uint32_t *rows, int h, int w, int top, bool on) {
    int left = 16 - w / 2;
    for (int y = 0; y < h; y++) {
        int r = top + y;
        if (r < 0 || r >= H) continue;
        if (on) cv[r] |= sh(rows[y], left);
        else cv[r] &= ~sh(rows[y], left);
    }
}

static void cash(uint32_t amount, int top) { // "$25,000", centred, digits bottom-aligned
    char s[12];
    int  n = 0;
    char d[8];
    int  nd = 0;
    do d[nd++] = (char)('0' + amount % 10), amount /= 10;
    while (amount);
    s[n++] = '$';
    for (int i = nd - 1; i >= 0; i--) {
        s[n++] = d[i];
        if (i && i % 3 == 0) s[n++] = ',';
    }
    int w = 0;
    for (int i = 0; i < n; i++) {
        int g = s[i] == '$' ? 10 : s[i] == ',' ? 11 : s[i] - '0';
        w += din_digits_wh[g][0] + 1;
    }
    for (int i = 0, x = 16 - (w - 1) / 2; i < n; i++) {
        int g = s[i] == '$' ? 10 : s[i] == ',' ? 11 : s[i] - '0';
        int h = din_digits_wh[g][1], y = g == 11 ? top + 7 : g == 10 ? top - 1 : top + 8 - h;
        glyph16(din_digits[g], h, y, x, true);
        x += din_digits_wh[g][0] + 1;
    }
}

static void screen_mission(const idle_in_t *in) {
    static uint32_t seed = 0, last_t = 0;
    if (in->t < last_t || !seed) seed = rnd() | 1; // fresh luck each time the screen is shown
    last_t = in->t;
    uint32_t loop = in->t / FRAME_MS / 150;
    int      f    = in->rest ? 149 : (int)((in->t / FRAME_MS) % 150);
    bool     wasted = !in->rest && hash(loop * 2654435761u ^ seed) % 3 == 0; // about 1 in 3 goes wrong
    memset(cv, 0, sizeof(cv));
    for (int i = 0; i < 5; i++) glyph16(kana_heavy[i], kana_heavy_wh[i][1], 66 + i * 12, 16 - kana_heavy_wh[i][0] / 2, true);
    if (!wasted) {
        if (f >= 10) { // the stamp slams in from big
            static uint32_t stamp[H];
            uint32_t        keep[H];
            memcpy(keep, cv, sizeof(cv));
            memset(cv, 0, sizeof(cv));
            rows32(w_mission, W_MISSION_H, W_MISSION_W, 14, true);
            rows32(w_passed, W_PASSED_H, W_PASSED_W, 29, true);
            cv[11] |= span(1, 30), cv[43] |= span(1, 30);
            memcpy(stamp, cv, sizeof(cv));
            memcpy(cv, keep, sizeof(cv));
            int s100 = 220 - (f - 10) * 30;
            if (s100 < 100) s100 = 100;
            int jolt = (f == 14 || f == 16) ? 1 : 0;
            for (int r = 0; r < H; r++)
                for (int c = 0; c < W; c++) {
                    int sr = 28 + ((r - 28) * 200 / s100 + (r >= 28 ? 1 : -1)) / 2, sc = 16 + ((c - 16) * 200 / s100 + (c >= 16 ? 1 : -1)) / 2;
                    if (sr >= 0 && sr < H && sc >= 0 && sc < W && (stamp[sr] >> sc & 1)) set(c + jolt, r);
                }
        }
        if (f >= 22) { // the cash rolls up
            uint32_t amt = (uint32_t)((f - 22) * (f - 22) * 6);
            cash(amt > 25000 ? 25000 : amt, 50);
        }
    } else { // everything drains to grey, then WASTED slams down
        int lvl = 16 - f / 5;
        if (lvl < 2) lvl = 2;
        for (int r = 0; r < H; r++) cv[r] &= dither_mask(r, lvl);
        if (f >= 40) {
            bool on = f % 50 < 48;
            for (int r = 26; r < 47; r++) cv[r] = on ? 0xFFFFFFFFu : 0;
            rows32(w_wasted, W_WASTED_H, W_WASTED_W, 30, false);
        }
    }
}

// ---------------------------------------------------------------- 16: sunset drive

#define DR_HOR 44
static float fmodp(float a, float m) { // modulo that stays positive
    a -= m * (float)(int)(a / m);
    return a < 0 ? a + m : a;
}

static void palm(float x, int base, float s, int side) {
    static const float fr[4][2] = {{-0.940f, -0.342f}, {-0.574f, -0.819f}, {0.574f, -0.819f}, {0.940f, -0.342f}}; // frond directions
    int h = (int)(26 * s);
    for (int k = 0; k < h; k++) { // trunk, leaning outward
        int tx = (int)(x + side * k * k * 0.012f * s);
        set(tx, base - k);
        if (s > 0.6f) set(tx + 1, base - k);
    }
    float tx = (float)(int)(x + side * h * h * 0.012f * s), ty = (float)(base - h);
    for (int i = 0; i < 4; i++)
        for (int t = 0; t < (int)(10 * s) + 2; t++) set((int)(tx + t * fr[i][0]), (int)(ty + t * fr[i][1] + t * t * 0.09f));
}

static void screen_drive(const idle_in_t *in) {
    int f = in->rest ? 0 : (int)((in->t / FRAME_MS) % 1200);
    memset(cv, 0, sizeof(cv));
    kana7_row(4, 0, true);
    for (int y = DR_HOR - 14; y < DR_HOR; y++) { // sun with gaps, sitting on the horizon
        if (y > DR_HOR - 9 && (y + f / 6) % 3 == 0) continue;
        for (int c = 0; c < W; c++) {
            float dx = c - 15.5f, dy = y - DR_HOR + 0.5f;
            if (dx * dx + dy * dy <= 169) set(c, y);
        }
    }
    cv[DR_HOR] = 0xFFFFFFFFu;
    for (int r = DR_HOR + 1; r < H; r++) { // road edges
        float t = (float)(r - DR_HOR) / (H - DR_HOR);
        set((int)(13.5f - t * 17), r), set((int)(18.5f + t * 17), r);
    }
    for (int k = 0; k < 12; k++) { // centre dashes rushing at you
        float z  = fmodp(k - f * 0.12f, 12) + 0.6f;
        int   r0 = DR_HOR + (int)(80 / z), r1 = DR_HOR + (int)(80 / (z - 0.35f));
        for (int r = r0 > DR_HOR + 1 ? r0 : DR_HOR + 1; r < (r1 < H ? r1 : H); r++) set(16, r);
    }
    for (int k = 0; k < 4; k++) { // palms coming toward you on both sides
        float z = fmodp(k * 3 - f * 0.08f, 12) + 0.8f, s = 1.6f / z;
        if (s > 1.9f || s < 0.35f) continue;
        int   base = DR_HOR + (int)(80 / z);
        float t    = (float)(base - DR_HOR) / (H - DR_HOR);
        if (base >= H + 40) continue;
        palm(15.5f - 3 - t * 17 - 2 * s, base, s * 1.3f, -1);
        palm(16.5f + 3 + t * 17 + 2 * s, base, s * 1.3f, 1);
    }
    // our car, seen from behind in the right lane, bobbing on the road and drifting a little
    static const char *const car[] = {
        "...#######...", "..#.......#..", ".#.........#.", "#############", "#...........#",
        "#.##.###.##.#", "#.##.#.#.##.#", "#....###....#", "#############", "##.........##", "##.........##",
    };
    int top = H - 19 + (f / 4) % 2, left = 18 + (int)(fsin(f * 0.02f) * 1.5f);
    for (int i = 0; i < 11; i++) {
        uint32_t m = 0;
        for (int c = 0; c < 13; c++)
            if (car[i][c] == '#') m |= 1u << (left + c);
        int a = i < 3 ? 3 - i : 0; // body is solid: clear the road/palms behind it
        cv[top + i] &= ~span(left + a - 1, left + 13 - a);
        cv[top + i] |= m;
    }
    cv[top - 1] &= ~span(left + 2, left + 10);
}

// ---------------------------------------------------------------- 17: neon skyline

#define SL_GROUND (H - 12)
typedef struct {
    uint8_t x, w, h;
} tower_t;
static tower_t  towers[8];
static uint8_t  n_towers = 0;
static uint32_t sl_win_at[H], sl_win_on[H]; // window positions, and which are lit

static void sl_init(void) {
    uint32_t h = 0x51CE;
    for (int x = 0; x < W && n_towers < 8;) {
        h        = hash(h + 1);
        int w    = 4 + (int)(h % 5), ht = 25 + (int)((h >> 8) % 36);
        towers[n_towers++] = (tower_t){(uint8_t)x, (uint8_t)w, (uint8_t)ht};
        for (int r = SL_GROUND - ht + 3; r < H - 14; r += 3)
            for (int c = x + 1; c < x + w - 1; c += 2)
                if (c < W) sl_win_at[r] |= 1u << c;
        x += w + 1;
    }
    for (int r = 0; r < H; r++) sl_win_on[r] = sl_win_at[r] & hash((uint32_t)r * 77);
}

static void screen_skyline(const idle_in_t *in) {
    if (!n_towers) sl_init();
    int f = in->rest ? 0 : (int)((in->t / FRAME_MS) % 2000);
    memset(cv, 0, sizeof(cv));
    for (int i = 0; i < 14; i++) // stars
        if (in->rest || (f + i * 11) % 40 > 3) set((i * 37) % 31, (i * 23) % 50 + 2);
    for (int i = 0; i < n_towers; i++) {
        int x = towers[i].x, w = towers[i].w, top = SL_GROUND - towers[i].h;
        for (int r = top; r < SL_GROUND; r++) set(x, r), set(x + w - 1, r);
        cv[top] |= span(x, x + w - 1);
        if (towers[i].h > 50) { // antenna with a blinking light
            for (int r = top - 6; r < top; r++) set(x + w / 2, r);
            if ((f / 10) % 2) set(x + w / 2 - 1, top - 6), set(x + w / 2 + 1, top - 6);
        }
    }
    for (int r = 0; r < H; r++) { // windows flick on and off
        if (!in->rest && sl_win_at[r])
            for (int c = 0; c < W; c++)
                if ((sl_win_at[r] >> c & 1) && rnd() % 100 == 0) sl_win_on[r] ^= 1u << c;
        cv[r] |= sl_win_on[r];
    }
    if (!in->rest) { // helicopter crossing, searchlight sweeping the towers
        int   hx = (int)fmodp(f * 0.25f, 50) - 9, hy = 14;
        float ang = fsin(f * 0.07f) * 0.45f;
        cv[hy] |= span(hx - 3, hx + 3), cv[hy - 3] |= span(hx - 5, hx + 5);
        set(hx + 4, hy - 1), set(hx - 4, hy + 1);
        for (int r = hy + 2; r < SL_GROUND; r++) {
            float spread = (r - hy) * 0.18f, cx = hx + (r - hy) * ang;
            for (int c = (int)(cx - spread); c <= (int)(cx + spread); c++) {
                float dc = c - cx;
                if (c >= 0 && c < W && bayer(c, r) < ((dc < 0 ? -dc : dc) < spread * 0.5f ? 6 : 3)) cv[r] ^= 1u << c;
            }
        }
    }
    for (int r = H - 11; r < H; r++) cv[r] = 0xFFFFFFFFu; // news ticker
    int tw = 14;
    for (int i = 0; i < 5; i++) tw += kana7_wh[i][0] + 2;
    int x0 = 32 - f % tw;
    for (int rep = 0; rep < 3; rep++)
        for (int i = 0, x = x0 + rep * tw; i < 5; x += kana7_wh[i][0] + 2, i++) glyph16(kana7[i], kana7_wh[i][1], H - 9, x, false);
}

// ---------------------------------------------------------------- 18: ripple pond (typing-reactive)
typedef struct {
    int8_t  x;
    int16_t y;
    uint8_t age, life, big;
} ring_t;
static ring_t rings[14];

static int isqrt(int v) { // floor(sqrt(v)) for small v
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

// A ring of radius rad (to 1/20 px) and about 1.1 px thick, thinned by `fade` (bayer level,
// 0 = solid), drawn from row `top` down. Whole-number maths only: the keyboard has no FPU,
// and doing this per pixel in floats made the ripple screen lag.
static void ring_draw(int x, int y, float rad, int fade, int top) {
    static uint32_t ge[4][16]; // ge[r & 3][f] = columns where bayer(c, r) >= f
    static bool     ready = false;
    if (!ready) {
        for (int r = 0; r < 4; r++)
            for (int f = 0; f < 16; f++) ge[r][f] = ~dither_mask(r, f);
        ready = true;
    }
    if (fade >= 16) return;
    if (fade < 0) fade = 0;
    int R = (int)(rad * 20 + 0.5f), lo = R > 11 ? (R - 11) * (R - 11) : 0, hi = (R + 11) * (R + 11); // x400
    int n = (R + 11) / 20;
    for (int dy = -n; dy <= n; dy++) {
        int r = y + dy;
        if (r < top || r >= H) continue;
        int d2 = dy * dy * 400, out = isqrt((hi - d2) / 400), in2 = lo - d2, in = 0;
        if (hi < d2) continue;
        if (in2 > 0) in = isqrt((in2 + 399) / 400), in += in * in * 400 < in2; // smallest dx with dx*dx*400 >= in2
        if (in > out) continue;
        uint32_t m = 0;
        if (in == 0) m = span(x - out, x + out);
        else m = span(x - out, x - in) | span(x + in, x + out);
        cv[r] |= m & ge[r & 3][fade];
    }
}

static void screen_pond(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(3, 0, true);
    if (!in->rest) {
        if (in->key)
            for (int i = 0; i < 14; i++)
                if (!rings[i].life) {
                    rings[i] = (ring_t){(int8_t)rnd_range(4, 27), (int16_t)rnd_range(26, 118), 0, (uint8_t)(16 + in->wpm / 6), in->wpm > 90};
                    break;
                }
        for (int i = 0; i < 14; i++)
            if (rings[i].life && ++rings[i].age > rings[i].life) rings[i].life = 0;
    }
    for (int i = 0; i < 14; i++) {
        ring_t *g = &rings[i];
        if (!g->life) continue;
        float rad  = 0.8f + g->age * 0.75f;
        int   fade = g->age * 16 / g->life; // thins out as it spreads (bayer 0..15)
        if (g->age < 3) set(g->x, g->y), set(g->x, g->y - 1);  // the splash
        ring_draw(g->x, g->y, rad, fade, 14);
        if (rad > 5) ring_draw(g->x, g->y, rad - 4, fade + 3, 14);  // a second, fainter ring inside
        if (g->big && rad > 9) ring_draw(g->x, g->y, rad - 8, fade + 6, 14);
    }
}

// ---------------------------------------------------------------- 19: fireworks (typing-reactive)
typedef struct {
    float   x, y, vx, vy;
    uint8_t life;
} spark_t;
static spark_t rockets[6], sparks[90];

static void screen_fireworks(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(H - 9, 0, true);   // the name sits at the bottom, like the crowd watching
    cv[H - 11] = 0xFFFFFFFFu;    // ground
    if (!in->rest) {
        if (in->key)
            for (int i = 0; i < 6; i++)
                if (!rockets[i].life) {
                    rockets[i] = (spark_t){(float)rnd_range(5, 26), H - 12, (frnd() - 0.5f) * 0.3f, -(3.0f + frnd() * 1.2f), 1};
                    break;
                }
        for (int i = 0; i < 6; i++) {
            spark_t *k = &rockets[i];
            if (!k->life) continue;
            k->x += k->vx, k->y += k->vy, k->vy += 0.07f;
            if (k->vy > -0.5f) { // top of the climb: burst
                k->life = 0;
                int n = 20 + in->wpm / 5, ring = rnd() >> 16 & 1;
                for (int j = 0, made = 0; j < 90 && made < n; j++)
                    if (!sparks[j].life) {
                        float a = made * 6.2831853f / n + frnd() * 0.2f, v = ring ? 1.9f : 0.8f + frnd() * 1.4f;
                        sparks[j] = (spark_t){k->x, k->y, fcos(a) * v * 0.7f, fsin(a) * v, (uint8_t)rnd_range(20, 32)};
                        made++;
                    }
            }
        }
        for (int j = 0; j < 90; j++) {
            spark_t *s = &sparks[j];
            if (!s->life) continue;
            s->x += s->vx, s->y += s->vy, s->vx *= 0.94f, s->vy = s->vy * 0.94f + 0.035f;
            if (--s->life == 0 || s->x < 0 || s->x >= W || s->y >= H - 12) s->life = 0;
        }
    }
    for (int i = 0; i < 6; i++)
        if (rockets[i].life) {
            int x = (int)(rockets[i].x + 0.5f), y = (int)rockets[i].y;
            for (int t = 0; t < 4; t++)
                if (t < 2 || (y + t) % 2) set(x, y + t); // rocket and its sputtering trail
        }
    for (int j = 0; j < 90; j++) {
        spark_t *s = &sparks[j];
        if (!s->life || (s->life < 7 && (s->life + j) % 2)) continue; // dying sparks twinkle
        int x = (int)(s->x + 0.5f), y = (int)(s->y + 0.5f);
        if (y >= 0 && y < H - 12) set(x, y);
        if (s->life > 22 && y - 1 >= 0) set(x, y - 1); // fresh sparks have a short tail
    }
}

// ---------------------------------------------------------------- 20: sand timer (typing-reactive)
#define SD_TOP 15 // sand falls from the spout here
#define SD_GRAINS 8 // grains per key; more fills the timer (and drains it) sooner
static uint32_t sand[H];
static int      sd_drain = 0; // frames into draining (0 = filling)
static int      sd_phase = 0, sd_goal = 0; // the spout sweeps side to side as you type: each key moves the goal on (angle, Q8)

static void sand_step(bool floor) {
    for (int r = H - 1; r >= SD_TOP; r--) {
        uint32_t row = sand[r];
        if (!row) continue;
        bool ltr = rnd() >> 16 & 1;
        for (int k = 0; k < W; k++) {
            int c = ltr ? k : W - 1 - k;
            if (!(row >> c & 1)) continue;
            if (r == H - 1) {
                if (!floor) sand[r] &= ~(1u << c); // floor open: it falls out
                continue;
            }
            int dirs[3] = {0, ltr ? -1 : 1, ltr ? 1 : -1};
            for (int d = 0; d < 3; d++) {
                int nc = c + dirs[d];
                if (nc < 0 || nc >= W || (sand[r + 1] >> nc & 1)) continue;
                sand[r] &= ~(1u << c), sand[r + 1] |= 1u << nc;
                break;
            }
        }
    }
}

static void screen_sand(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(2, 0, true);
    if (in->key && !sd_drain) sd_goal += 8344;                       // 0.2 rad
    sd_phase += (sd_goal - sd_phase) / 4;                            // glides there, and stops when you do
    if (sd_phase > (1 << 26)) sd_phase -= 1 << 26, sd_goal -= 1 << 26; // whole turns, so it never overflows
    int x = 16 + (11 * isin12(sd_phase >> 8) >> 12);                 // spout centre: columns x - 4 .. x + 3
    if (!in->rest) {
        if (sd_drain) {
            for (int i = 0; i < 2; i++) sand_step(false);
            bool empty = true;
            for (int r = 0; r < H; r++) empty &= !sand[r];
            if (++sd_drain > 30 && empty) sd_drain = 0;
        } else {
            if (in->key) { // SD_GRAINS per key, more when typing fast
                int n = SD_GRAINS + (in->wpm > 60) * 2 + (in->wpm > 100) * 2;
                for (int i = 0; i < n; i++) sand[SD_TOP + i / 2] |= 1u << (x - 2 + i % 2 * 2 + (rnd() >> 16 & 1));
            }
            for (int i = 0; i < 2; i++) sand_step(true); // falls two rows a frame, so a heavy pour keeps up
            if ((sand[SD_TOP + 6] & span(x - 6, x + 5)) == span(x - 6, x + 5)) sd_drain = 1; // full to the spout: open the floor
        }
    }
    for (int r = 0; r < H; r++) cv[r] |= sand[r];
    cv[SD_TOP - 4] |= 0x55555555u;                                                                                        // the rail it slides on
    cv[SD_TOP - 3] |= span(x - 4, x + 3), cv[SD_TOP - 2] |= span(x - 3, x + 2) & ~span(x - 1, x), cv[SD_TOP - 1] |= 1u << (x - 2) | 1u << (x + 1); // spout
    if (sd_drain && (sd_drain / 3) % 2) cv[H - 1] &= 0x0F0F0F0Fu; // the floor flickers open
}

// ---------------------------------------------------------------- 21: warp (typing-reactive)
typedef struct {
    float x, y, z;
} star_t;
static star_t wstars[44];
static float  wp_speed = 0, wp_kick = 0;

static void star_new(star_t *s, float z) { s->x = frnd() * 2 - 1, s->y = frnd() * 2 - 1, s->z = z; }
static bool star_xy(const star_t *s, float z, int *c, int *r) {
    *c = (int)(16 + s->x / z * 9), *r = (int)(60 + s->y / z * 34);
    return *c >= 0 && *c < W && *r >= 0 && *r < H - 12;
}

static void screen_warp(const idle_in_t *in) {
    static bool ready = false;
    if (!ready)
        for (int i = 0; i < 44; i++) star_new(&wstars[i], 0.2f + frnd() * 3), ready = true;
    memset(cv, 0, sizeof(cv));
    kana7_row(H - 9, 0, true);
    if (!in->rest) {
        float want = 0.004f + in->wpm * 0.00045f;
        wp_speed += (want - wp_speed) * 0.08f;
        if (in->key) wp_kick += 0.02f;
        wp_kick *= 0.85f;
    }
    float v = in->rest ? 0 : wp_speed + wp_kick;
    for (int i = 0; i < 44; i++) {
        star_t *s  = &wstars[i];
        float   z0 = s->z;
        s->z -= v * (1 + s->z);
        int c, r, c0, r0;
        if (s->z < 0.05f || !star_xy(s, s->z, &c, &r)) {
            star_new(s, 2.5f + frnd() * 0.7f);
            continue;
        }
        if (!star_xy(s, z0, &c0, &r0)) c0 = c, r0 = r;
        int n = abs(r - r0) > abs(c - c0) ? abs(r - r0) : abs(c - c0); // streak from where it was
        for (int k = 0; k <= n; k++) set(c0 + (c - c0) * k / (n ? n : 1), r0 + (r - r0) * k / (n ? n : 1));
        if (s->z < 0.4f) set(c + 1, r); // close stars are bigger
    }
    cv[H - 12] |= 0x11111111u << ((in->t / FRAME_MS) % 4 * (v > 0.03f)); // dashed bow line, runs when fast
}

// ---------------------------------------------------------------- 22: punch tape (typing-reactive)
#define PT_HEAD 100 // punch head rows
#define PT_PITCH 4
static const char pt_msg[] = "RANDOLF ";
static uint8_t    pt_row[40]; // punched codes, newest first
static int        pt_n = 0, pt_scroll = 0, pt_thunk = 0, pt_chad_y[8], pt_chad_x[8], pt_bin = 0;

static void screen_tape(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(3, 0, true);
    if (!in->rest) {
        if (in->key) {
            memmove(pt_row + 1, pt_row, sizeof(pt_row) - 1);
            uint8_t code = (uint8_t)pt_msg[pt_n++ % (sizeof(pt_msg) - 1)];
            pt_row[0]    = code;
            pt_scroll    = PT_PITCH, pt_thunk = 3;
            for (int b = 0, k = 0; b < 8 && k < 8; b++)
                if (code >> b & 1)
                    for (; k < 8; k++)
                        if (!pt_chad_y[k]) {
                            pt_chad_y[k] = PT_HEAD + 8, pt_chad_x[k] = 6 + b * 3 + (b > 2 ? 3 : 0);
                            break;
                        }
        }
        if (pt_scroll) pt_scroll--;
        if (pt_thunk) pt_thunk--;
        for (int k = 0; k < 8; k++)
            if (pt_chad_y[k] && (pt_chad_y[k] += 2) >= H - 4) {
                pt_chad_y[k] = 0;
                if (++pt_bin > 60) pt_bin = 0; // emptied
            }
    }
    for (int r = 12; r < PT_HEAD + 4; r++) cv[r] |= 1u << 3 | 1u << 28; // tape edges
    for (int i = 0; i < 40; i++) { // punched rows move up from the head
        int y = PT_HEAD - 2 - i * PT_PITCH - pt_scroll;
        if (y < 13) break;
        for (int b = 0; b < 8; b++)
            if (pt_row[i] >> b & 1) {
                int x = 6 + b * 3 + (b > 2 ? 3 : 0);
                cv[y] |= 3u << x, cv[y + 1] |= 3u << x;
            }
        set(15, y), set(16, y); // sprocket hole
    }
    for (int r = 13; r < PT_HEAD + 4; r += 1) // unpunched sprocket track continues below
        if ((PT_HEAD - 2 - r - pt_scroll) % PT_PITCH == 0 && r > PT_HEAD - 2) set(15, r), set(16, r);
    int hd = PT_HEAD + (pt_thunk ? 1 : 0); // punch head: a box across the tape
    cv[hd] |= span(1, 30), cv[hd + 7] |= span(1, 30);
    for (int r = hd; r <= hd + 7; r++) cv[r] |= 1u << 1 | 1u << 30;
    cv[hd + 3] |= span(5, 26) & 0x6DB6DB6Du;
    for (int k = 0; k < 8; k++)
        if (pt_chad_y[k]) set(pt_chad_x[k], pt_chad_y[k]);
    int pile = pt_bin / 12; // chad bin at the bottom fills up
    cv[H - 1] |= span(4, 27);
    for (int r = 0; r < pile; r++) cv[H - 2 - r] |= span(6, 25) & (r % 2 ? 0x55555555u : 0xAAAAAAAAu);
    for (int r = H - 7; r < H; r++) cv[r] |= 1u << 4 | 1u << 27;
}

// ---------------------------------------------------------------- 23: seismograph (typing-reactive)
#define SG_PEN 112 // the pen writes here; the paper moves up
static int8_t sg_hist[H];
static float  sg_amp = 0, sg_ph = 0;
static int    sg_scroll = 0;

static void screen_seismo(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(3, 0, true);
    cv[13] |= span(0, W - 1);
    if (!in->rest) {
        if (in->key) sg_amp += 3.0f + in->wpm / 22.0f;
        if (sg_amp > 11) sg_amp = 11;
        sg_amp *= 0.84f;
        sg_ph += 1.7f + frnd() * 1.0f;
        memmove(sg_hist + 1, sg_hist, sizeof(sg_hist) - 1);
        sg_hist[0] = (int8_t)(sg_amp * fsin(sg_ph) + (sg_amp > 1 ? (frnd() - 0.5f) * 1.6f : 0));
        sg_scroll++;
    }
    for (int r = 15; r <= SG_PEN; r++) { // paper rails and minute ticks, moving with the paper
        if ((r + sg_scroll) % 3 == 0) cv[r] |= 1u << 0 | 1u << 31;
        if ((r + sg_scroll) % 16 == 0) cv[r] |= span(0, 2) | span(29, 31);
    }
    for (int i = 0; SG_PEN - i > 15; i++) {
        int x0 = 16 + sg_hist[i], x1 = 16 + sg_hist[i + 1];
        cv[SG_PEN - i] |= span(x0 < x1 ? x0 : x1, x0 < x1 ? x1 : x0);
    }
    int px = 16 + sg_hist[0]; // the pen and its arm down to the base
    for (int r = SG_PEN + 1; r <= 121; r++) set(px + (16 - px) * (r - SG_PEN) / (121 - SG_PEN), r);
    cv[SG_PEN + 1] |= span(px - 1, px + 1);
    for (int r = 122; r < H; r++) cv[r] |= r == 122 || r == H - 1 ? span(6, 25) : 1u << 6 | 1u << 25;
}

// ---------------------------------------------------------------- 24: soda (typing-reactive)
#define SO_SURF 16
typedef struct {
    float   x, y, ph;
    uint8_t rad, live;
} bub_t;
static bub_t   bubs[28];
static uint8_t pops[8][3]; // x, frames left, unused
static float   so_slosh = 0, so_t = 0;
static const uint8_t so_spots[3] = {6, 15, 25}; // bubbles stream up from scratches in the glass

static int so_surf(int c) { return SO_SURF + (int)(so_slosh * fsin(c * 0.55f + so_t) + 0.5f); }

static void screen_soda(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    kana7_row(3, 0, true);
    if (!in->rest) {
        so_t += 0.35f, so_slosh *= 0.96f;
        if (in->key) {
            so_slosh += 0.25f;
            int n = 1 + (in->wpm > 60) + (in->wpm > 100);
            for (int k = 0; k < n; k++)
                for (int i = 0; i < 28; i++)
                    if (!bubs[i].live) {
                        int big = in->wpm < 50 ? rnd_range(1, 2) : rnd_range(0, 1); // slow typing: fat bubbles
                        bubs[i] = (bub_t){so_spots[rnd() % 3] + frnd() * 2 - 1, 123, frnd() * 6, (uint8_t)big, 1};
                        break;
                    }
        }
        if (so_slosh > 1.6f) so_slosh = 1.6f;
        for (int i = 0; i < 28; i++) {
            bub_t *b = &bubs[i];
            if (!b->live) continue;
            b->y -= 0.5f + b->rad * 0.35f + (123 - b->y) * 0.006f, b->ph += 0.3f;
            if (b->y - b->rad <= so_surf((int)b->x) + 1) { // reaches the top: pop
                b->live = 0;
                for (int k = 0; k < 8; k++)
                    if (!pops[k][1]) { pops[k][0] = (uint8_t)b->x, pops[k][1] = 4; break; }
            }
        }
        for (int k = 0; k < 8; k++)
            if (pops[k][1]) pops[k][1]--;
    }
    for (int c = 1; c < W - 1; c++) set(c, so_surf(c));
    for (int r = SO_SURF - 3; r < H; r++) cv[r] |= 1u << 0 | 1u << 31; // the glass
    cv[H - 1] |= span(0, W - 1);
    for (int i = 0; i < 28; i++) {
        bub_t *b = &bubs[i];
        if (!b->live) continue;
        int x = (int)(b->x + fsin(b->ph) * 0.9f + 0.5f), y = (int)(b->y + 0.5f);
        if (b->rad == 0) set(x, y);
        else ring_draw(x, y, b->rad, 0, 0);
    }
    for (int k = 0; k < 8; k++)
        if (pops[k][1]) { // a little spray above the surface
            int x = pops[k][0], s = so_surf(x), up = 5 - pops[k][1];
            set(x - up, s - 1 - up / 2), set(x + up, s - 1 - up / 2);
            if (pops[k][1] > 2) set(x, s - 2 - up);
        }
}

// ---------------------------------------------------------------- 25: thunderstorm (typing-reactive)
#define ST_GROUND (H - 12)
static int     st_charge = 0, st_bolt = 0;
static int8_t  st_path[H];
static uint32_t st_branch[H];
static struct {
    int8_t  x;
    int16_t y;
} st_rain[32];
static float st_drift = 0;

static int st_cloud_bot(int c) { return 20 + (int)(3 * fsin(c * 0.5f + st_drift) + 2 * fsin(c * 1.3f - st_drift * 0.7f)); }

static void st_strike(void) {
    int x = rnd_range(8, 23);
    memset(st_path, -1, sizeof(st_path)), memset(st_branch, 0, sizeof(st_branch));
    for (int r = st_cloud_bot(x); r < ST_GROUND; r++) {
        int j = rnd() % 7;
        x += j == 0 ? -2 : j == 1 ? 2 : j < 4 ? -1 : j < 6 ? 1 : 0;
        x = x < 3 ? 3 : x > 28 ? 28 : x;
        st_path[r] = (int8_t)x;
        if (r % 23 == 9 && r < ST_GROUND - 30) { // a fork that fizzles out
            int bx = x, d = rnd() & 1 ? 1 : -1, len = rnd_range(10, 22);
            for (int k = 1; k < len && r + k < ST_GROUND; k++) {
                if (rnd() % 3) bx += d;
                if (bx >= 0 && bx < W) st_branch[r + k] |= 1u << bx;
            }
        }
    }
    st_bolt = 9;
}

static void screen_storm(const idle_in_t *in) {
    memset(cv, 0, sizeof(cv));
    if (!in->rest) {
        st_drift += 0.03f;
        if (in->key) {
            st_charge += 9 + in->wpm / 6;
            for (int k = 0; k < 1 + (in->wpm > 70); k++)
                for (int i = 0; i < 32; i++)
                    if (st_rain[i].y <= 0) { st_rain[i].x = (int8_t)rnd_range(0, 33), st_rain[i].y = (int16_t)st_cloud_bot(16); break; }
        } else if (st_charge > 0) st_charge--;
        if (st_bolt) st_bolt--;
        else if (st_charge >= 256) st_charge = 0, st_strike();
        for (int i = 0; i < 32; i++)
            if (st_rain[i].y > 0) {
                st_rain[i].y += 5;
                if (st_rain[i].y % 2) st_rain[i].x--;
                if (st_rain[i].y >= ST_GROUND) st_rain[i].y = 0;
            }
    }
    int glow = st_charge * 16 / 256; // the cloud flickers more as it charges
    for (int c = 0; c < W; c++) {
        int bot = st_cloud_bot(c);
        for (int r = 0; r <= bot; r++) {
            bool on = r == bot || r == bot - 1 ? true : bayer(c, r) < 5;
            if (!in->rest && glow > 4 && (int)(rnd() % 40) < glow - 4) on = !on;
            if (on) set(c, r);
        }
    }
    for (int i = 0; i < 32; i++)
        if (st_rain[i].y > 0)
            for (int k = 0; k < 3; k++) set(st_rain[i].x + k / 2, st_rain[i].y - k);
    cv[ST_GROUND] |= span(0, W - 1);
    kana7_row(H - 9, 0, true);
    if (st_bolt) {
        for (int r = 0; r < ST_GROUND; r++) {
            uint32_t m = st_branch[r];
            if (st_path[r] >= 0) m |= (st_bolt > 3 ? 3u : 1u) << st_path[r];
            if (st_bolt <= 2) m &= checker(r);
            cv[r] = (cv[r] & ~(m << 1 | m >> 1)) | m;
        }
        if (st_bolt > 5) { // the hit: sparks on the ground
            int x = st_path[ST_GROUND - 1];
            for (int k = 1; k < 4; k++) set(x - k * 2, ST_GROUND - k), set(x + k * 2, ST_GROUND - k);
        }
        if (st_bolt == 9 || st_bolt == 7)
            for (int r = 0; r < H; r++) cv[r] = ~cv[r]; // flash
    }
}

// ---------------------------------------------------------------- 26: scratch card (typing-reactive)
#define SC_PITCH 5
#define SC_ROWS (H / SC_PITCH + 1)
#define SC_LEN (SC_ROWS * 28)
static uint32_t sc_mask[H];
static int      sc_pos = 0, sc_done = 0;

static void sc_xy(int p, int *x, int *y) {
    int row = p / 28, k = p % 28;
    *y = 1 + row * SC_PITCH, *x = row % 2 ? 29 - k : 2 + k;
}
static void sc_scratch(int x, int y, int rad) {
    for (int r = y - rad - 1; r <= y + rad + 1; r++)
        for (int c = x - rad - 1; c <= x + rad + 1; c++) {
            int d = (c - x) * (c - x) + (r - y) * (r - y), edge = (int)(hash((uint32_t)(r * 32 + c)) % 3);
            if (r >= 0 && r < H && c >= 0 && c < W && d <= rad * rad + edge) sc_mask[r] |= 1u << c;
        }
}

static void screen_scratch(const idle_in_t *in) {
    if (!in->rest) {
        if (sc_pos < SC_LEN) {
            if (in->key) {
                int step = 3 + in->wpm / 40, rad = in->wpm > 90 ? 4 : 3;
                for (int k = 0; k < step && sc_pos < SC_LEN; k++, sc_pos++) {
                    int x, y;
                    sc_xy(sc_pos, &x, &y);
                    sc_scratch(x, y, rad);
                }
            }
        } else if (++sc_done > 110) sc_pos = sc_done = 0;
        if (sc_done > 70) // the foil wipes back on from the top
            for (int r = 0; r < (sc_done - 70) * 4 && r < H; r++) sc_mask[r] = 0;
    }
    for (int r = 0; r < H; r++) {
        uint32_t foil = dither_mask(r, 4) | (hash((uint32_t)r * 7919u) & hash((uint32_t)r * 104729u) & 0x11111111u);
        cv[r] = (logo[r] & sc_mask[r]) | (foil & ~sc_mask[r]);
    }
    if (!in->rest && sc_done && sc_done < 14 && (sc_done / 3) % 2)
        for (int r = 0; r < H; r++) cv[r] = ~cv[r];
    if (sc_pos < SC_LEN && sc_pos) { // the coin, resting where it stopped
        int x, y;
        sc_xy(sc_pos, &x, &y);
        for (int r = y - 3; r <= y + 3; r++)
            if (r >= 0 && r < H) cv[r] &= ~span(x - 3, x + 3);
        ring_draw(x, y, 2.6f, 0, 0);
        set(x, y);
    }
}

// ---------------------------------------------------------------- 27: garden (typing-reactive)
#define GD_POT 114
typedef struct {
    float   x, dir;
    int16_t y;
    uint8_t len, max, live;
} tip_t;
static tip_t    gd_tip[7];
static uint32_t gd_plant[H], gd_flower[H];
static int      gd_rr = 0, gd_wilt = 0;
static bool     gd_ready = false;
static const uint8_t gd_bloom[5] = {0x04, 0x0E, 0x1B, 0x0E, 0x04};

static void gd_reset(void) {
    memset(gd_tip, 0, sizeof(gd_tip)), memset(gd_plant, 0, sizeof(gd_plant)), memset(gd_flower, 0, sizeof(gd_flower));
    gd_tip[0] = (tip_t){16, 0, GD_POT - 1, 0, 120, 1};
    gd_wilt = 0, gd_ready = true;
}

static void gd_grow(void) {
    for (int n = 0; n < 7; n++) {
        tip_t *t = &gd_tip[gd_rr = (gd_rr + 1) % 7];
        if (!t->live) continue;
        t->dir += (frnd() - 0.5f) * 0.35f;
        if (t->x < 6) t->dir += 0.15f;
        if (t->x > 25) t->dir -= 0.15f;
        t->dir = t->dir < -0.8f ? -0.8f : t->dir > 0.8f ? 0.8f : t->dir;
        t->x += t->dir, t->y--, t->len++;
        int x = (int)(t->x + 0.5f);
        gd_plant[t->y] |= 1u << x;
        if (gd_rr == 0 && t->y > 85) gd_plant[t->y] |= 1u << (x + 1); // thick trunk
        if (t->len % 9 == 5) { // a leaf
            int s = t->dir > 0 ? -1 : 1;
            gd_plant[t->y] |= sh(1u << x, s) | sh(1u << x, 2 * s);
            gd_plant[t->y - 1] |= sh(1u << x, 2 * s) | sh(1u << x, 3 * s);
        }
        if (t->len % 16 == 10 && t->y > 40)
            for (int k = 0; k < 7; k++)
                if (!gd_tip[k].live) {
                    gd_tip[k] = (tip_t){t->x, t->dir > 0 ? -0.6f : 0.6f, t->y, 0, (uint8_t)rnd_range(20, 45), 1};
                    break;
                }
        if (t->y <= 18 || t->len >= t->max) { // blooms
            t->live = 0;
            for (int k = 0; k < 5; k++)
                if (t->y - 4 + k >= 0) gd_flower[t->y - 4 + k] |= sh(gd_bloom[k], x - 2);
        }
        return;
    }
}

static void screen_garden(const idle_in_t *in) {
    if (!gd_ready) gd_reset();
    bool alive = false;
    for (int k = 0; k < 7; k++) alive |= gd_tip[k].live;
    if (!in->rest) {
        if (alive && in->key)
            for (int k = 0; k < 2 + in->wpm / 40; k++) gd_grow();
        if (!alive && ++gd_wilt > 130) gd_reset();
    }
    memset(cv, 0, sizeof(cv));
    kana7_row(3, 0, true);
    int fade = gd_wilt < 70 ? 16 : 16 - (gd_wilt - 70) * 16 / 50, fall = gd_wilt < 60 ? 0 : (gd_wilt - 60) * 2;
    for (int r = 12; r < GD_POT; r++) {
        cv[r] |= gd_plant[r] & dither_mask(r, fade < 0 ? 0 : fade);
        int fr = r - fall; // petals drop off
        if (fr >= 0) cv[r] |= gd_flower[fr];
    }
    for (int r = GD_POT; r < H; r++) { // the pot
        int in_ = (r - GD_POT) / 4;
        cv[r] |= r < GD_POT + 2 ? span(8, 23) : r == H - 1 ? span(9 + in_, 22 - in_) : 1u << (9 + in_) | 1u << (22 - in_);
    }
}

// ---------------------------------------------------------------- 28: snow shake (typing-reactive)
#define SN_MAX 110
typedef struct {
    float x, y, vx, vy;
} flake_t;
static flake_t  flakes[SN_MAX];
static int      sn_n = 0;
static uint32_t sn_pile[H];
static bool     sn_ready = false;

static bool sn_solid(int c, int r) { return c < 0 || c >= W || r >= H || (r >= 0 && ((logo[r] | sn_pile[r]) >> c & 1)); }

static void screen_snow(const idle_in_t *in) {
    if (!sn_ready) {
        for (int r = H - 3; r < H; r++) sn_pile[r] = ~0u;
        for (int i = 0; i < 60; i++) flakes[sn_n++] = (flake_t){frnd() * 31, frnd() * 100, 0, 0.3f};
        sn_ready = true;
    }
    if (!in->rest) {
        if (in->key) { // shake: knock snow off whatever it's sitting on
            float kick = 0.8f + in->wpm / 60.0f;
            for (int k = 0, n = 3 + in->wpm / 12; k < n * 4 && n && sn_n < SN_MAX; k++) {
                int c = rnd() % W;
                for (int r = 0; r < H; r++)
                    if (sn_pile[r] >> c & 1) {
                        if (r > 0 && sn_solid(c, r - 1)) break;
                        sn_pile[r] &= ~(1u << c), n--;
                        flakes[sn_n++] = (flake_t){c, r, (frnd() - 0.5f) * kick, -(0.4f + frnd() * 0.6f) * kick};
                        break;
                    }
            }
            for (int i = 0; i < sn_n; i++) flakes[i].vx += (frnd() - 0.5f) * kick * 0.6f, flakes[i].vy -= frnd() * kick * 0.3f;
        }
        for (int i = 0; i < sn_n; i++) {
            flake_t *f = &flakes[i];
            f->vy = f->vy + 0.035f > 0.55f ? 0.55f : f->vy + 0.035f;
            f->vx = f->vx * 0.9f + (frnd() - 0.5f) * 0.12f;
            float nx = f->x + f->vx, ny = f->y + f->vy;
            if (nx < 0) nx = 0, f->vx = -f->vx;
            if (nx > W - 1) nx = W - 1, f->vx = -f->vx;
            if (ny < 0) ny = 0, f->vy = -f->vy * 0.3f;
            int c = (int)(nx + 0.5f), r = (int)(ny + 0.5f), c0 = (int)(f->x + 0.5f), r0 = (int)(f->y + 0.5f);
            if (!sn_solid(c, r)) { f->x = nx, f->y = ny; continue; }
            if (f->vy < 0) { f->vy = 0; continue; }
            int s = rnd() & 1 ? 1 : -1; // slide off a corner, or settle
            if (!sn_solid(c0 + s, r0 + 1)) f->x = c0 + s, f->y = r0 + 1;
            else if (!sn_solid(c0 - s, r0 + 1)) f->x = c0 - s, f->y = r0 + 1;
            else if (!sn_solid(c0, r0) && r0 >= 0) sn_pile[r0] |= 1u << c0, flakes[i--] = flakes[--sn_n];
        }
    }
    for (int r = 0; r < H; r++) cv[r] = (logo[r] & ~(logo[r] >> 1 & logo[r] << 1 & (r > 0 ? logo[r - 1] : 0) & (r < H - 1 ? logo[r + 1] : 0))) | sn_pile[r];
    for (int i = 0; i < sn_n; i++) set((int)(flakes[i].x + 0.5f), (int)(flakes[i].y + 0.5f));
}

// ---------------------------------------------------------------- entry points

bool idle_wants_card(uint8_t screen) {
    if (screen != IDLE_PACHINKO || !pk_card) return false;
    pk_card = false;
    return true;
}

void idle_resume(uint8_t screen) {
    if (screen == IDLE_PACHINKO) pk_new_round();
}

void idle_seed(uint32_t seed) { rng ^= hash(seed) | 1; }

void idle_init(const uint8_t *raw) { // upright (r, c) = panel (x = r, y = 31 - c)
    for (int r = 0; r < H; r++) {
        uint32_t v = 0;
        for (int c = 0; c < W; c++) {
            int y = 31 - c;
            if (raw[(y >> 3) * 128 + r] >> (y & 7) & 1) v |= 1u << c;
        }
        logo[r] = v;
    }
}

// ---------------------------------------------------------------- 30: ランドルフ in 3D
// The logo's five kana as solid blocks (4 pixels deep). They tumble one after another, then
// line up to spell the name and hold. Integer math (angles 1024 per turn, Q12 values, Q4
// positions) and a depth buffer; faces shaded by dithering.

#define K3_STAGGER 8  // frames between one kana starting to tumble and the next
#define K3_TUMBLE 55  // frames each kana tumbles
#define K3_PERIOD 140 // the name then holds until the loop starts again
static const uint8_t k3_rows[5][2] = {{33, 47}, {51, 64}, {69, 83}, {87, 100}, {105, 118}};
static int16_t       k3_z[H][W];
static uint8_t       k3_l[H][W];

typedef struct {
    int cx, sx, cy, sy, cz, sz;
} k3_rot_t;
static void k3_rotate(const k3_rot_t *m, int *x, int *y, int *z) { // around x, then y, then z
    int X = *x, Y = *y, Z = *z, t;
    t = (Y * m->cx - Z * m->sx) >> 12, Z = (Y * m->sx + Z * m->cx) >> 12, Y = t;
    t = (X * m->cy + Z * m->sy) >> 12, Z = (-X * m->sy + Z * m->cy) >> 12, X = t;
    t = (X * m->cz - Y * m->sz) >> 12, Y = (X * m->sz + Y * m->cz) >> 12, X = t;
    *x = X, *y = Y, *z = Z;
}
static void k3_splat(int x, int y, int z, int light) { // camera space, Q4; light Q12
    int k = (70 * 16 << 12) / (z + 70 * 16); // perspective
    int c = (16 * 16 + (x * k >> 12)) >> 4, r = (64 * 16 + (y * k >> 12)) >> 4;
    if (r < 0 || r >= H || c < 0 || c >= W || z >= k3_z[r][c]) return;
    k3_z[r][c] = (int16_t)z;
    k3_l[r][c] = (uint8_t)(light >> 4 > 255 ? 255 : light >> 4);
}

static void k3_clear(void) {
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++) k3_z[r][c] = INT16_MAX;
}
static void k3_flush(void) { // the depth buffer onto the canvas, shaded by dithering
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++) {
            if (k3_z[r][c] == INT16_MAX) continue;
            int L = k3_l[r][c], level = L > 192 ? 16 : L > 128 ? 10 : L > 72 ? 6 : L > 26 ? 3 : 1;
            if (bayer(c, r) < level) set(c, r);
        }
}

static void screen_kana3d(const idle_in_t *in) {
    int f = in->rest ? 0 : (int)((in->t / FRAME_MS) % K3_PERIOD);
    k3_clear();
    for (int i = 0; i < 5; i++) {
        int      r0 = k3_rows[i][0], r1 = k3_rows[i][1], cr = (r0 + r1) * 8; // kana centre row, Q4
        int      ph = ease12((f - i * K3_STAGGER) * 4096 / K3_TUMBLE);
        int      sgn = i % 2 ? 1 : -1, az = sgn * -(98 * isin12(ph >> 3) >> 12); // 0.6 rad wobble
        k3_rot_t m  = {icos12(ph >> 2), isin12(ph >> 2), icos12(sgn * (ph >> 2)), isin12(sgn * (ph >> 2)), icos12(az), isin12(az)};
        int      nx = 0, ny = 0, nz = 4096; // how squarely the faces point at you
        k3_rotate(&m, &nx, &ny, &nz);
        int face = nz < 0 ? -nz : nz;
        for (int r = r0; r <= r1; r++)
            for (int c = 0; c < W; c++) {
                if (!(logo[r] >> c & 1)) continue;
                for (int zz = -32; zz <= 32; zz += 16) { // faces at +-2 px, side walls between
                    int x = c * 16 + 8 - 256, y = r * 16 + 8 - cr, z = zz;
                    k3_rotate(&m, &x, &y, &z);
                    k3_splat(x, y + cr - 64 * 16, z, (zz == -32 || zz == 32) ? face : 1229);
                }
            }
    }
    memset(cv, 0, sizeof(cv));
    k3_flush();
}

// ---------------------------------------------------------------- 31: terrain flyover
// Flying low over endless wireframe hills under a small moon. Rows of the landscape are drawn
// near to far, and each column only draws above what's already there, so hills hide what's
// behind them; the far rows are dotted.

// Whole-number maths throughout (the float version was the heaviest screen by far). Depth is
// in tenths, angles 1024 per turn (x8 bits of fraction), heights Q12, screen positions Q4.
#define TF_ANG(cx, cz, x, z10) (int)(((uint32_t)((x) * (cx)) + (uint32_t)(z10) * (cz)) >> 8) // radians per unit, pre-scaled
static int tf_height(int x, uint32_t z10) { // Q12
    int s = isin12(TF_ANG(0, 334, 0, z10));                       // sin(z * 0.08): ridges come and go
    s     = s > 0 ? (s * s >> 12) * s >> 12 : 0;
    return 4 * isin12(TF_ANG(14602, 501, x, z10)) + 3 * isin12(TF_ANG(-8344, 1126, x, z10)) + 2 * isin12(TF_ANG(37548, 2086, x, z10)) +
           (6 * s * icos12(TF_ANG(10431, 0, x, 0)) >> 12);
}

static void screen_terrain(const idle_in_t *in) {
    uint32_t f = in->rest ? 0 : (in->t / FRAME_MS) % 200000, travel = f * 5; // tenths: half a unit a frame
    uint8_t  top[W];
    memset(cv, 0, sizeof(cv));
    memset(top, H, sizeof(top));
    for (int i = 0; i < 26; i++) {
        int     z10 = 20 + i * 16 - (int)(travel % 16), zz = z10 + 60; // rows 1.6 apart, nearest first
        int     pc[33], pr[33];
        uint8_t seg[W];
        memset(seg, H, sizeof(seg));
        for (int j = 0; j < 33; j++) {
            int x = -16 + j, y = tf_height(x, (uint32_t)z10 + travel) * 4 / 5 - 8 * 4096; // Q12
            pc[j] = 16 * 16 + x * 540 * 16 / zz, pr[j] = 34 * 16 + 5400 * 16 / zz - (y * 9600 / zz >> 12);
        }
        for (int j = 0; j < 32; j++) {
            int dc = pc[j + 1] - pc[j], dr = pr[j + 1] - pr[j];
            int m  = (abs(dc) > abs(dr) ? abs(dc) : abs(dr)) >> 4;
            if (m < 1) m = 1;
            for (int s = 0; s <= m; s++) {
                int fc = pc[j] + dc * s / m + 8, fr = pr[j] + dr * s / m + 8;
                if (fc < 0 || fr < 0 || (fc >> 4) >= W) continue;
                int c = fc >> 4, r = fr >> 4;
                if (r >= top[c] || (z10 >= 200 && (c + r) % 2)) continue; // hidden behind nearer hills / far ones dotted
                set(c, r);
                if (r < seg[c]) seg[c] = (uint8_t)r;
            }
        }
        for (int c = 0; c < W; c++)
            if (seg[c] < top[c]) top[c] = seg[c];
    }
    cv[8] |= 3u << 24, cv[9] |= 1u << 23 | 1u << 26, cv[10] |= 1u << 23 | 1u << 26, cv[11] |= 3u << 24; // moon
}

// ---------------------------------------------------------------- shared: little 3D helpers
// WHOLE NUMBERS ONLY in these screens. The keyboard's chip has no FPU: float maths runs in
// software, and the float versions of terrain and the lanterns crashed the right half. Points
// are Q4 (1/16 px), angles 1024 per turn, sines and scales Q12 (isin12 / icos12 below).

typedef struct {
    int x, y, z; // Q4
} p3_t;

static k3_rot_t rot_make(int ax, int ay, int az) { return (k3_rot_t){icos12(ax), isin12(ax), icos12(ay), isin12(ay), icos12(az), isin12(az)}; }
static p3_t     rot3(const k3_rot_t *m, p3_t p) { return k3_rotate(m, &p.x, &p.y, &p.z), p; } // around x, then y, then z
static void     pjq(p3_t p, int cy16, int *c, int *r) {                                          // perspective, the camera 70 px back; Q4 out
    int d = p.z + 70 * 16, k = (70 * 16 << 12) / (d > 16 ? d : 16);
    *c = 16 * 16 + (p.x * k >> 12), *r = cy16 + (p.y * k >> 12);
}
static int clamp_q4(int v) { return v > 8000 * 16 ? 8000 * 16 : v < -8000 * 16 ? -8000 * 16 : v; }
static void iline(int c0, int r0, int c1, int r1, int dash) { // Q4 endpoints; every `dash`-th pixel
    c0 = clamp_q4(c0), r0 = clamp_q4(r0);
    int dc = clamp_q4(c1) - c0, dr = clamp_q4(r1) - r0, n = (abs(dc) > abs(dr) ? abs(dc) : abs(dr)) / 16;
    if (n < 1) n = 1;
    if (n > 400) n = 400;
    for (int k = 0; k <= n; k += dash) set((c0 + dc * k / n + 8) >> 4, (r0 + dr * k / n + 8) >> 4);
}
static void line3(p3_t a, p3_t b, int cy16, int dash) {
    int c0, r0, c1, r1;
    pjq(a, cy16, &c0, &r0), pjq(b, cy16, &c1, &r1);
    iline(c0, r0, c1, r1, dash);
}
static int isqrt32(uint32_t v) { // floor(sqrt(v))
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) v -= r + b, r = (r >> 1) + b;
        else r >>= 1;
        b >>= 2;
    }
    return (int)r;
}

// 3x5 pixel font for the stats and heatmap numbers; bit 14 = top left, row by row
static const char     f35_chars[] = "0123456789KEYSPAWMTINGD:HRUOB";
static const uint16_t f35[]       = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF, 0x5BAD, 0x79A7, 0x5A92, 0x79CF, 0x7BE4, 0x2BED, 0x5B7D, 0x5FED, 0x7492, 0x7497, 0x6B6D, 0x796F, 0x6B6E, 0x0410, 0x5BED, 0x6BAD, 0x5B6F, 0x7B6F, 0x6BAE};
static void tiny_text(const char *s, int top, int left) {
    for (; *s; s++, left += 4) {
        const char *p = strchr(f35_chars, *s);
        if (!*s || !p) continue;
        uint16_t g = f35[p - f35_chars];
        for (int k = 0; k < 15; k++)
            if (g >> (14 - k) & 1) set(left + k % 3, top + k / 3);
    }
}

// ---------------------------------------------------------------- 32: torii tunnel
// Flying forward through an endless line of torii gates. The path bends slowly one way,
// straightens, then bends the other; the camera faces along it, so the gates ahead swing
// off to the side of the bend. Distances Q4.

#define TO_SP (7 * 16)     // distance between gates
#define TO_LOOP (70 * 16)  // one bend each way, then it repeats
#define TO_FRAMES 240      // frames per loop (12 s)
#define TO_BEND (72)       // how hard the path bends: 4.5 px
#define TO_HEAD (-1654)    // the path's slope at most: -4.5 * 2pi / 70, Q12

static int to_path(int s) { return -TO_BEND * isin12(s * 64 / 70) >> 12; } // sideways position at distance s (64/70 = 1024 per loop)
static int to_o, to_d, to_dash;                                              // the gate being drawn: offset, distance
static void to_seg(int x0, int y0, int x1, int y1) {
    iline(256 + (x0 + to_o) * 544 / to_d, 960 + y0 * 544 / to_d, 256 + (x1 + to_o) * 544 / to_d, 960 + y1 * 544 / to_d, to_dash);
}

static void screen_torii(const idle_in_t *in) {
    int f = in->rest ? 0 : (int)((in->t / FRAME_MS) % TO_FRAMES);
    int cam = f * TO_LOOP / TO_FRAMES, p0 = to_path(cam), head = TO_HEAD * icos12(cam * 64 / 70) >> 12;
#define TO_OFF(d) (to_path(cam + (d)) - p0 - (head * (d) >> 12)) // the path d ahead, relative to where we look
    memset(cv, 0, sizeof(cv));
    for (int i = 8; i < 180; i += 6) { // the path's edges, dotted, bending with it
        int d = i * 4, o = TO_OFF(d);
        set((256 + (-58 + o) * 544 / d) >> 4, (960 + 144 * 544 / d) >> 4), set((256 + (58 + o) * 544 / d) >> 4, (960 + 144 * 544 / d) >> 4);
    }
    int first = (cam + TO_SP - 1) / TO_SP;
    for (int g = first + 6; g >= first - 1; g--) { // far to near
        int d = g * TO_SP - cam + 24;
        if (d < 19) continue;
        to_o = TO_OFF(d), to_d = d, to_dash = d > 30 * 16 ? 2 : 1;
        for (int side = -1; side <= 1; side += 2) { // posts, two pixels thick up close
            to_seg(side * 51, 144, side * 46, -112);
            if (d < 12 * 16) {
                int e = side * d * 3 / 80;
                to_seg(side * 51 + e, 144, side * 46 + e, -112);
            }
        }
        to_seg(-74, -122, 74, -122); // kasagi (top beam), with kicked-up ends
        to_seg(-74, -122, -82, -134), to_seg(74, -122, 82, -134);
        to_seg(-69, -112, 69, -112);
        to_seg(-61, -83, 61, -83); // nuki (lower beam)
        to_seg(0, -112, 0, -83);
    }
#undef TO_OFF
}

// ---------------------------------------------------------------- 33: 開 in 3D
// A solid 開 (kai) turning back and forth. The face toward you is solid; the side walls are
// only drawn at the strokes' edges, dotted, so the character stays readable as it turns.
// Integer maths and the depth buffer from ランドルフ in 3D.

#define KAI_W 26
#define KAI_H 29
static const uint32_t kai_px[KAI_H] = { // Hiragino Sans W6, 30 px
    0x00000000, 0x03FFCFFF, 0x03FFCFFF, 0x0381CE06, 0x0381CE0E, 0x03FFCFFE, 0x03FFCFFE, 0x0381CE06, 0x03C1CE0E, 0x03FFCFFE,
    0x03FFCFFE, 0x03800006, 0x038FFFC6, 0x038FFFC6, 0x0383CF06, 0x03818606, 0x03818606, 0x0383CF06, 0x039FFFE6, 0x039FFFE6,
    0x03818706, 0x03818706, 0x03818706, 0x03818386, 0x03C18386, 0x01F981C6, 0x01F981CF, 0x00F8008F, 0x00000000};

static bool kai_at(int r, int c) { return r >= 0 && r < KAI_H && c >= 0 && c < KAI_W && (kai_px[r] >> c & 1); }
static void kai_splat(int x, int y, int z, int light) { // camera space, Q4; light 0..255. Flat (no perspective), a bit taller
    int c = (16 * 16 + (x * 269 >> 8)) >> 4, r = (64 * 16 + (y * 358 >> 8)) >> 4;
    if (r < 0 || r >= H || c < 0 || c >= W || z >= k3_z[r][c]) return;
    k3_z[r][c] = (int16_t)z, k3_l[r][c] = (uint8_t)light;
}

static void screen_kai3d(const idle_in_t *in) {
    int      f = in->rest ? 0 : (int)((in->t / FRAME_MS) % 100), a = f * 1024 / 100;
    int      yaw = 139 * isin12(a) >> 12, pitch = 41 * isin12(2 * a + 163) >> 12; // 0.85 and 0.25 rad
    k3_rot_t m   = {icos12(pitch), isin12(pitch), icos12(yaw), isin12(yaw), 4096, 0};
    k3_clear();
    for (int r = 0; r < KAI_H; r++)
        for (int c = 0; c < KAI_W; c++) {
            if (!kai_at(r, c)) continue;
            bool el = !kai_at(r, c - 1), er = !kai_at(r, c + 1), eu = !kai_at(r - 1, c), ed = !kai_at(r + 1, c);
            for (int sr = 4; sr <= 12; sr += 8)
                for (int sc = 4; sc <= 12; sc += 8) {
                    int x = c * 16 + sc - KAI_W * 8, y = r * 16 + sr - KAI_H * 8, z = -24, X, Y, Z;
                    X = x, Y = y, Z = z, k3_rotate(&m, &X, &Y, &Z), kai_splat(X, Y, Z, 255); // the face toward you
                    if (!((el && sc < 8) || (er && sc > 8) || (eu && sr < 8) || (ed && sr > 8))) continue;
                    for (int zz = -12; zz <= 24; zz += 12) X = x, Y = y, Z = zz, k3_rotate(&m, &X, &Y, &Z), kai_splat(X, Y, Z, 77);
                }
        }
    memset(cv, 0, sizeof(cv));
    k3_flush();
}

// ---------------------------------------------------------------- 34: paper lanterns
// Three lanterns at different depths, each swinging on its cord and slowly turning: ribs
// around, seams top to bottom (the back ones hidden), caps top and bottom.

static const int16_t ln_rib[7]  = {1249, 3165, 3884, 4096, 3884, 3165, 1249}; // rib radius, top to bottom, Q12
static const int16_t ln_seam[9] = {1249, 2867, 3602, 3978, 4096, 3978, 3602, 2867, 1249};

static void screen_lanterns(const idle_in_t *in) {
    static const int16_t L[3][4] = {{-7, 6, 30, 16}, {8, 0, 10, 21}, {-2, 60, -4, 26}}; // x, cord top, depth (px), size (Q4)
    int                  f = in->rest ? 0 : (int)((in->t / FRAME_MS) % 100), t = f * 1024 / 100;
    memset(cv, 0, sizeof(cv));
    for (int i = 0; i < 3; i++) {
        int x0 = L[i][0] * 16, top = L[i][1] * 16, z0 = L[i][2] * 16, size = L[i][3];
        int swing = 29 * isin12(t + i * 326) >> 12, spin = t + i * 163, cord = 18 * size; // 0.18 rad; 2 rad; 1 rad
        int hx = x0 + (isin12(swing) * cord >> 12), hy = top + (icos12(swing) * cord >> 12); // a pendulum hanging from (x0, top)
        int R = 5 * size, Hh = 7 * size, mid = hy + Hh - 64 * 16;
        line3((p3_t){x0, top - 64 * 16, z0}, (p3_t){hx, hy - 64 * 16, z0}, 64 * 16, z0 < 20 * 16 ? 1 : 2);
        for (int ring = 0; ring < 7; ring++) { // ribs of the paper
            int  rr = R * ln_rib[ring] >> 12, yy = mid + (ring - 3) * Hh / 3;
            p3_t prev = {hx + rr, yy, z0};
            for (int m = 1; m <= 24; m++) {
                int  a = m * 1024 / 24;
                p3_t p = {hx + (rr * icos12(a) >> 12), yy, z0 + (rr * isin12(a) >> 12)};
                line3(prev, p, 64 * 16, isin12(a - 21) < 819 ? 1 : 3); // front solid, back sparse
                prev = p;
            }
        }
        for (int m = 0; m < 6; m++) { // seams, turning as it spins; the back ones hidden
            int a = spin + m * 1024 / 6, ca = icos12(a), sa = isin12(a);
            if (sa > 614) continue;
            p3_t prev = {0, 0, 0};
            for (int s = 0; s < 9; s++) {
                int  rr = R * ln_seam[s] >> 12;
                p3_t p  = {hx + (rr * ca >> 12), mid + (s - 4) * Hh / 4, z0 + (rr * sa >> 12)};
                if (s) line3(prev, p, 64 * 16, 2);
                prev = p;
            }
        }
        for (int cap = -1; cap <= 1; cap += 2) {
            int c, r;
            pjq((p3_t){hx, mid + cap * Hh, z0}, 64 * 16, &c, &r);
            iline(c - 2 * size, r, c + 2 * size, r, 1);
        }
    }
}

// ---------------------------------------------------------------- 35: origami crane
// A wireframe paper crane, flapping as it turns and bobs.

enum { CR_FRONT, CR_BACK, CR_TOP, CR_BELLY, CR_NECK, CR_HEAD, CR_TAIL, CR_LW, CR_RW, CR_LR, CR_RR, CR_N };
static const int8_t  cr_v[CR_N][3] = {{0, 0, 8}, {0, 0, -8}, {0, 4, 0}, {0, -5, 0}, {0, 18, 16}, {0, 16, 21}, {0, 18, -18}, {-26, 4, -2}, {26, 4, -2}, {-2, 3, 0}, {2, 3, 0}}; // half-pixels
static const uint8_t cr_e[15][2]   = {{CR_FRONT, CR_TOP}, {CR_TOP, CR_BACK}, {CR_BACK, CR_BELLY}, {CR_BELLY, CR_FRONT}, {CR_FRONT, CR_NECK}, {CR_TOP, CR_NECK}, {CR_NECK, CR_HEAD}, {CR_BACK, CR_TAIL},
                                    {CR_TOP, CR_TAIL}, {CR_LR, CR_LW}, {CR_FRONT, CR_LW}, {CR_BACK, CR_LW}, {CR_RR, CR_RW}, {CR_FRONT, CR_RW}, {CR_BACK, CR_RW}};

static void screen_crane(const idle_in_t *in) {
    int      f = in->rest ? 0 : (int)((in->t / FRAME_MS) % 200), t = f * 1024 / 100; // two flaps a turn; one turn per 200 frames
    int      flap = isin12(2 * t), bob = 64 * isin12(2 * t + 163) >> 12;              // bob: 4 px
    k3_rot_t m    = rot_make(57 + (24 * isin12(t) >> 12), t / 2, 0);                 // 0.35 + 0.15 sin t rad; half a turn per loop
    p3_t     P[CR_N];
    for (int i = 0; i < CR_N; i++) {
        int y = cr_v[i][1] * 4096; // Q12 half-pixels
        if (i == CR_LW || i == CR_RW) y = 4 * 4096 + 16 * flap; // wings: 2 + 8 sin
        // x 1.15, in Q4 from half-pixels: * 16 * 1.15 / 2 = 9.2
        P[i] = rot3(&m, (p3_t){cr_v[i][0] * 92 / 10, -(y * 92 / 10 >> 12), cr_v[i][2] * 92 / 10});
    }
    memset(cv, 0, sizeof(cv));
    for (int e = 0; e < 15; e++) {
        p3_t a = P[cr_e[e][0]], b = P[cr_e[e][1]];
        line3(a, b, 64 * 16 + bob, a.z + b.z < 64 ? 1 : 2);
    }
}

// ---------------------------------------------------------------- 36: ball in a box
// A shaded ball bouncing around a tall wireframe box that slowly turns; it squashes as it
// hits the floor, and its shadow follows it there. The ball moves in Q8 px.

#define BB_X 10
#define BB_Y 44
#define BB_Z 10
static int bb[6] = {-4 * 256, -30 * 256, 3 * 256, 141, 0, -102}; // x y z, vx vy vz (0.55, 0, -0.4)

static void screen_ballbox(const idle_in_t *in) {
    int      f   = in->rest ? 0 : (int)(in->t / FRAME_MS);
    k3_rot_t m   = rot_make(41, 81 + (int)((uint32_t)f * 2133 / 1000 % 1024), 0); // tilted 0.25 rad; a quarter turn every 6 s
    bool     hit = false;
    if (!in->rest) {
        bb[4] += 46, bb[0] += bb[3], bb[1] += bb[4], bb[2] += bb[5]; // gravity 0.18
        if (bb[1] > (BB_Y - 4) * 256) bb[1] = (BB_Y - 4) * 256, bb[4] = -5 * 256, hit = true; // the same height every bounce
        if (abs(bb[0]) > (BB_X - 4) * 256) bb[3] = -bb[3], bb[0] = bb[0] > 0 ? (BB_X - 4) * 256 : -(BB_X - 4) * 256;
        if (abs(bb[2]) > (BB_Z - 4) * 256) bb[5] = -bb[5], bb[2] = bb[2] > 0 ? (BB_Z - 4) * 256 : -(BB_Z - 4) * 256;
    }
    memset(cv, 0, sizeof(cv));
    for (int i = 0; i < 8; i++)
        for (int j = i + 1; j < 8; j++) {
            int d = i ^ j;
            if (d != 1 && d != 2 && d != 4) continue; // corners one step apart: an edge
            p3_t a = rot3(&m, (p3_t){(i & 4 ? BB_X : -BB_X) * 16, (i & 2 ? BB_Y : -BB_Y) * 16, (i & 1 ? BB_Z : -BB_Z) * 16});
            p3_t b = rot3(&m, (p3_t){(j & 4 ? BB_X : -BB_X) * 16, (j & 2 ? BB_Y : -BB_Y) * 16, (j & 1 ? BB_Z : -BB_Z) * 16});
            line3(a, b, 64 * 16, a.z + b.z < 0 ? 1 : 3);
        }
    int sc, sr, c, r;
    pjq(rot3(&m, (p3_t){bb[0] >> 4, BB_Y * 16, bb[2] >> 4}), 64 * 16, &sc, &sr);
    for (int dc = -2; dc <= 2; dc += 2) set((sc >> 4) + dc, sr >> 4);
    pjq(rot3(&m, (p3_t){bb[0] >> 4, bb[1] >> 4, bb[2] >> 4}), 64 * 16, &c, &r);
    int cc = c >> 4, rr = r >> 4;
    for (int dr = -5; dr <= 5; dr++)
        for (int dc = -5; dc <= 5; dc++) { // in 1/64ths: lit from the upper left, flattened on a bounce
            int ry = hit ? dr * 64 * 10 / 24 : dr * 16, rx = hit ? dc * 64 * 6 / 40 : dc * 16;
            if (rx * rx + ry * ry > 64 * 64) continue;
            int lx = rx + 26, ly = ry + 26, Lq = 4096 - (lx * lx + ly * ly); // 1 - (x+.4)^2 - (y+.4)^2, Q12
            int level = Lq > 3072 ? 16 : Lq > 2048 ? 10 : Lq > 1147 ? 6 : Lq > 410 ? 3 : 1;
            if (bayer(cc + dc, rr + dr) < level) set(cc + dc, rr + dr);
        }
}

// ---------------------------------------------------------------- 37 and 38: typing stats
// Counted all the time (whatever screen is showing), from the key positions the left half
// sends over: presses per key, the total, peak speed and time spent typing since power-up.

static uint16_t ks_count[2][4][6];
static uint8_t  ks_flash[2][4][6];
static uint32_t ks_total = 0, ks_typed_ms = 0, ks_last_now = 0;
static uint8_t  ks_peak = 0;

static void keystats_track(const idle_in_t *in) {
    for (int h = 0; h < 2; h++)
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 6; c++)
                if (ks_flash[h][r][c]) ks_flash[h][r][c]--;
    for (int i = 0; i < in->nkeys; i++) {
        uint8_t k = in->keys[i], h = k >> 7, r = k >> 3 & 3, c = k & 7;
        if (c > 5) continue;
        if (ks_count[h][r][c] < UINT16_MAX) ks_count[h][r][c]++;
        ks_flash[h][r][c] = 3, ks_total++;
    }
    if (in->wpm > ks_peak) ks_peak = in->wpm;
    uint32_t dt = in->now - ks_last_now;
    if (ks_last_now && in->idle < 2000 && dt < 500) ks_typed_ms += dt; // typing: a key in the last 2 s
    ks_last_now = in->now;
}

static int utoa10(uint32_t v, char *out) { // decimal; returns the length
    char tmp[11];
    int  n = 0;
    do tmp[n++] = (char)('0' + v % 10), v /= 10;
    while (v);
    for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    out[n] = 0;
    return n;
}

static void centred_number(uint32_t v, int top) {
    char s[11];
    int  n = utoa10(v, s);
    tiny_text(s, top, (W - (4 * n - 1)) / 2);
}

// Your keyboard (both halves, as you look at it), each key shaded by how much you press it,
// relative to your most-pressed key; keys flash as you press them. Total presses below.
static void screen_heatmap(const idle_in_t *in) {
    (void)in;
    uint16_t top = 1;
    for (int h = 0; h < 2; h++)
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 6; c++)
                if (ks_count[h][r][c] > top) top = ks_count[h][r][c];
    memset(cv, 0, sizeof(cv));
    for (int h = 0; h < 2; h++)
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 6; c++) {
                if (r == 3 && (h == 0 ? c < 3 : c > 2)) continue; // three thumb keys a side
                int x = 1 + c * 5, y = 18 + h * 52 + r * 6 + (r == 3 ? 2 : 0);
                int q = (int)((uint32_t)ks_count[h][r][c] * 256 / top), level = q * isqrt(q * 256) / 256 * 16 / 256; // ^1.5: favourites stand out
                for (int dy = 0; dy < 5; dy++)
                    for (int dx = 0; dx < 4; dx++)
                        if (ks_flash[h][r][c] || dy == 0 || dy == 4 || dx == 0 || dx == 3 || bayer(x + dx, y + dy) < level) set(x + dx, y + dy);
            }
    centred_number(ks_total, 112);
}

// Keys pressed, peak WPM and time spent typing since power-up, in tall digits that roll like
// an odometer: the old digit slides up and out as the new one comes in from below. Carries
// ripple right to left (199 -> 200), so fast typing keeps the last digit spinning.

#define ST_ROLL 5 // frames a digit takes to roll over
#define ST_DH 10  // digit height (the 3x5 font, doubled)
static char    st_shown[3][8], st_old[3][8];
static uint8_t st_roll[3][8]; // frames left: the last ST_ROLL roll, any before that wait their turn

static void tall_char(char ch, int top, int left, int clip0, int clip1) { // rows clip0..clip1 only
    const char *p = ch ? strchr(f35_chars, ch) : 0;
    if (!p) return;
    uint16_t g = f35[p - f35_chars];
    for (int k = 0; k < 15; k++) {
        if (!(g >> (14 - k) & 1)) continue;
        for (int d = 0; d < 2; d++) {
            int r = top + k / 3 * 2 + d;
            if (r >= clip0 && r <= clip1) set(left + k % 3, r);
        }
    }
}

static void screen_stats(const idle_in_t *in) {
    static const char *labels[3] = {"KEYS", "PEAK WPM", "TYPED"};
    char               val[3][8];
    uint32_t           keys = ks_total > 999999 ? 999999 : ks_total, mins = ks_typed_ms / 60000, hrs = mins / 60 > 99 ? 99 : mins / 60;
    utoa10(keys, val[0]), utoa10(ks_peak, val[1]);
    int n = utoa10(hrs, val[2]);
    val[2][n] = ':', val[2][n + 1] = (char)('0' + mins % 60 / 10), val[2][n + 2] = (char)('0' + mins % 10), val[2][n + 3] = 0;
    memset(cv, 0, sizeof(cv));
    for (int s = 0, y = 10; s < 3; s++, y += 38) {
        tiny_text(labels[s], y, 1);
        iline(0, (y + 7) * 16, 31 * 16, (y + 7) * 16, 2);
        int len = (int)strlen(val[s]), top = y + 12;
        for (int i = 0; i < 6; i++) {
            char ch = i < len ? val[s][i] : 0;
            if (ch != st_shown[s][i]) { // starts rolling; the further left, the later (a carry)
                st_old[s][i]   = st_roll[s][i] > ST_ROLL ? st_old[s][i] : st_shown[s][i];
                st_shown[s][i] = ch;
                st_roll[s][i]  = (uint8_t)(ST_ROLL + (len - 1 - i > 0 ? len - 1 - i : 0));
            }
            int x = 1 + i * 5, k = st_roll[s][i];
            if (k > ST_ROLL) tall_char(st_old[s][i], top, x, top, top + ST_DH - 1); // waiting for the carry
            else if (k) {
                int off = (ST_ROLL - k + 1) * (ST_DH + 2) / (ST_ROLL + 1); // how far it has rolled
                tall_char(st_old[s][i], top - off, x, top, top + ST_DH - 1);
                tall_char(ch, top + ST_DH + 2 - off, x, top, top + ST_DH - 1);
            } else
                tall_char(ch, top, x, top, top + ST_DH - 1);
            if (k && !in->rest) st_roll[s][i]--;
        }
    }
}

// ---------------------------------------------------------------- 39: flock
// Fourteen little birds flocking (stay together, match speed, keep a little apart). A key
// startles the ones near a random spot; they scatter and then drift back together.

#define FL_N 14
static int  fl[FL_N][4]; // x y vx vy, Q8 px
static bool fl_ready = false;

static int rnd_q8(int lo, int span) { return lo * 256 + (int)(rnd() % (uint32_t)(span * 256)); } // lo .. lo + span, Q8

static void screen_flock(const idle_in_t *in) {
    if (!fl_ready) {
        for (int i = 0; i < FL_N; i++) fl[i][0] = rnd_q8(4, 24), fl[i][1] = rnd_q8(20, 88), fl[i][2] = rnd_q8(-1, 2), fl[i][3] = rnd_q8(-1, 2);
        fl_ready = true;
    }
    if (!in->rest) {
        bool startle = in->key && (rnd() & 1);
        int  sx = rnd_q8(4, 24), sy = rnd_q8(20, 88);
        for (int i = 0; i < FL_N; i++) {
            int *b = fl[i], mx = 0, my = 0, mvx = 0, mvy = 0, sepx = 0, sepy = 0;
            for (int j = 0; j < FL_N; j++) {
                mx += fl[j][0], my += fl[j][1], mvx += fl[j][2], mvy += fl[j][3];
                if (j != i && abs(fl[j][0] - b[0]) + abs(fl[j][1] - b[1]) < 4 * 256) sepx += b[0] - fl[j][0], sepy += b[1] - fl[j][1];
            }
            // stay together (0.004 / 0.002), match speed (0.05), keep apart (0.06): in 1/1024ths
            b[2] += ((mx / FL_N - b[0]) * 4 + (mvx / FL_N - b[2]) * 51 + sepx * 61) / 1024;
            b[3] += ((my / FL_N - b[1]) * 2 + (mvy / FL_N - b[3]) * 51 + sepy * 61) / 1024;
            if (startle && abs(b[0] - sx) + abs(b[1] - sy) < 30 * 256) b[2] += (b[0] - sx) * 154 / 1024, b[3] += (b[1] - sy) * 102 / 1024;
            if (b[0] < 3 * 256) b[2] += 77;
            if (b[0] > 28 * 256) b[2] -= 77;
            if (b[1] < 10 * 256) b[3] += 77;
            if (b[1] > 118 * 256) b[3] -= 77;
            int lim = startle ? 563 : 307, sp = isqrt32((uint32_t)(b[2] * b[2] + b[3] * b[3])); // 2.2 / 1.2 px a frame
            if (sp > lim) b[2] = b[2] * lim / sp, b[3] = b[3] * lim / sp;
            b[0] += b[2], b[1] += b[3];
        }
    }
    int f = (int)(in->t / FRAME_MS);
    memset(cv, 0, sizeof(cv));
    for (int i = 0; i < FL_N; i++) {
        int x = fl[i][0], y = fl[i][1], vx = fl[i][2], vy = fl[i][3], sp = abs(vx) > abs(vy) ? abs(vx) : abs(vy);
        if (sp < 3) sp = 256;
        int ux = vx * 205 / sp, uy = vy * 205 / sp, wing = 1 + (in->rest ? 0 : (f / 3 + (x >> 8)) % 2); // wings flap; 0.8 px
        set((x + 128) >> 8, (y + 128) >> 8);
        set((x - ux * 3 / 2 - uy * wing + 128) >> 8, (y - uy * 3 / 2 + ux * wing + 128) >> 8);
        set((x - ux * 3 / 2 + uy * wing + 128) >> 8, (y - uy * 3 / 2 - ux * wing + 128) >> 8);
    }
}

// ---------------------------------------------------------------- 40: life
// Conway's Game of Life on the whole screen (the edges wrap). Every key drops a glider in
// somewhere, so typing keeps the colony going; if it settles into something that just sits
// or blinks for a while, a glider drops in anyway (so nothing sits still long enough to burn in).

static uint32_t lf[H], lf_old[H]; // now, and two generations ago
static bool     lf_ready = false;
static int      lf_still = 0;

static void lf_add(uint32_t m, uint32_t *s0, uint32_t *s1, uint32_t *s2) { // bit-sliced counter, saturating at 4+
    uint32_t c0 = *s0 & m, c1;
    *s0 ^= m, c1 = *s1 & c0, *s1 ^= c0, *s2 |= c1;
}
static uint32_t rotl1(uint32_t v) { return v << 1 | v >> 31; }
static uint32_t rotr1(uint32_t v) { return v >> 1 | v << 31; }

static void lf_glider(void) {
    int  c = rnd_range(2, W - 4), r = rnd_range(2, H - 4);
    bool fx = rnd() & 1, fy = rnd() & 1; // any of the four diagonal directions
    static const uint8_t g[5][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
    for (int i = 0; i < 5; i++) lf[r + (fy ? 2 - g[i][1] : g[i][1])] |= 1u << (c + (fx ? 2 - g[i][0] : g[i][0]));
}

static void screen_life(const idle_in_t *in) {
    if (!lf_ready) {
        memset(lf, 0, sizeof(lf));
        for (int i = 0; i < 500; i++) lf[rnd() % H] |= 1u << (rnd() % W);
        lf_ready = true;
    }
    if (!in->rest) {
        for (int i = 0; i < in->nkeys || (in->key && i == 0); i++) lf_glider();
        if ((in->t / FRAME_MS) % 2 == 0) {
            static uint32_t prev[H], next[H];
            memcpy(prev, lf, sizeof(lf));
            for (int r = 0; r < H; r++) {
                uint32_t a = prev[(r + H - 1) % H], b = prev[r], c = prev[(r + 1) % H], s0 = 0, s1 = 0, s2 = 0;
                lf_add(rotl1(a), &s0, &s1, &s2), lf_add(a, &s0, &s1, &s2), lf_add(rotr1(a), &s0, &s1, &s2);
                lf_add(rotl1(b), &s0, &s1, &s2), lf_add(rotr1(b), &s0, &s1, &s2);
                lf_add(rotl1(c), &s0, &s1, &s2), lf_add(c, &s0, &s1, &s2), lf_add(rotr1(c), &s0, &s1, &s2);
                next[r] = s1 & ~s2 & (s0 | b); // 3 neighbours, or 2 and already alive
            }
            lf_still = memcmp(next, lf_old, sizeof(lf)) ? 0 : lf_still + 1;
            memcpy(lf_old, prev, sizeof(lf));
            memcpy(lf, next, sizeof(lf));
            if (lf_still > 40) lf_glider(), lf_still = 0;
        }
    }
    memcpy(cv, lf, sizeof(cv));
}

// ---------------------------------------------------------------- 41: VI
// A big outlined VI (our own lettering: a heavy left stroke, a thin right one, a plain I).
// It starts up close: a pen traces along one edge and round a corner, the camera easing from
// the pen to frame the corner, then it cuts to another corner, four times. Then the camera pulls back while every
// traced piece grows out to its full edge and the rest of the outline draws in, revealing
// the whole VI. It fills with a dithered sunset gradient, a sheen crosses it now and then,
// and it clears to start over.

#define VI_NE 11
static const int8_t vi_pt[VI_NE][2] = { // screen pixels at full view, centre (0, 0)
    {-15, -32}, {-8, -32}, {-3, 14}, {1, -32}, {6, -32}, {-1, 32}, {-8, 32}, // V
    {9, -32}, {15, -32}, {15, 32}, {9, 32}};                                  // I
static const uint8_t vi_edge[VI_NE][2] = {{6, 0}, {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {7, 8}, {8, 9}, {9, 10}, {10, 7}};
static const uint8_t vi_shot[4][2]     = {{0, 1}, {3, 4}, {7, 8}, {5, 6}}; // edge into the corner, edge out of it
#define VI_SHOT 22    // frames per close-up
#define VI_SHOTS 4
#define VI_IN (12 * 16) // traced before the corner (Q4, at full view)
#define VI_AFTER (6 * 16) // and after it
#define VI_ZOOM 1152   // how close the close-ups are: 4.5x, Q8
#define VI_OUT 34     // frames pulling back
#define VI_FILL 16    // frames the gradient fades in
#define VI_HOLD 120   // frames it holds (the sheen crosses twice)
#define VI_CLEAR 12   // frames it takes to clear
#define VI_LOOP (VI_SHOTS * VI_SHOT + VI_OUT + VI_FILL + VI_HOLD + VI_CLEAR)
static uint32_t vi_mask[H]; // inside the letters, at full view
static int      vi_len[VI_NE]; // Q4
static bool     vi_ready = false;

static bool vi_inside(int c, int r) { // even-odd test against both outlines, at the pixel's centre (in half-pixels)
    int  X = 2 * c - 31, Y = 2 * r - 127;
    bool in = false;
    for (int e = 0; e < VI_NE; e++) {
        const int8_t *p = vi_pt[vi_edge[e][0]], *q = vi_pt[vi_edge[e][1]];
        if ((2 * p[1] > Y) == (2 * q[1] > Y)) continue;
        int d = q[1] - p[1], lhs = (X - 2 * p[0]) * d, rhs = (q[0] - p[0]) * (Y - 2 * p[1]); // X < crossing, without dividing
        if (d > 0 ? lhs < rhs : lhs > rhs) in = !in;
    }
    return in;
}
static void vi_at(int e, int t, int *x, int *y) { // a point t (Q12, 0..4096) along edge e; Q4
    const int8_t *p = vi_pt[vi_edge[e][0]], *q = vi_pt[vi_edge[e][1]];
    *x = p[0] * 16 + ((q[0] - p[0]) * 16 * t >> 12), *y = p[1] * 16 + ((q[1] - p[1]) * 16 * t >> 12);
}

static void screen_vi(const idle_in_t *in) {
    if (!vi_ready) {
        for (int r = 0; r < H; r++)
            for (int c = 0; c < W; c++)
                if (vi_inside(c, r)) vi_mask[r] |= 1u << c;
        for (int e = 0; e < VI_NE; e++) {
            int dx = (vi_pt[vi_edge[e][1]][0] - vi_pt[vi_edge[e][0]][0]) * 16, dy = (vi_pt[vi_edge[e][1]][1] - vi_pt[vi_edge[e][0]][1]) * 16;
            vi_len[e] = isqrt32((uint32_t)(dx * dx + dy * dy));
        }
        vi_ready = true;
    }
    int f = in->rest ? VI_SHOTS * VI_SHOT + VI_OUT + VI_FILL : (int)((in->t / FRAME_MS) % VI_LOOP); // resting: the finished logo
    int out0 = VI_SHOTS * VI_SHOT, fill0 = out0 + VI_OUT, clear0 = fill0 + VI_FILL + VI_HOLD;
    int lo[VI_NE] = {0}, hi[VI_NE] = {0}, zoom = 256, cx = 0, cy = 0, px = 0, py = 0; // zoom Q8; positions Q4; lo/hi Q12
    for (int k = 0; k < VI_SHOTS && k * VI_SHOT <= f; k++) { // the pieces traced so far
        int a = vi_shot[k][0], b = vi_shot[k][1];
        int l1 = vi_len[a] < VI_IN ? vi_len[a] : VI_IN, l2 = vi_len[b] < VI_AFTER ? vi_len[b] : VI_AFTER;
        int d = (f - k * VI_SHOT) * (l1 + l2) / (VI_SHOT - 4); // how far the pen has gone
        if (d > l1 + l2) d = l1 + l2;
        lo[a] = 4096 - l1 * 4096 / vi_len[a], hi[a] = d < l1 ? lo[a] + d * 4096 / vi_len[a] : 4096;
        if (d > l1) hi[b] = (d - l1) * 4096 / vi_len[b];
        if (d < l1) vi_at(a, hi[a], &px, &py);
        else vi_at(b, hi[b], &px, &py);
        int sx, sy, ex, ey; // the camera eases from where the pen starts to the corner and the edge after it
        vi_at(a, lo[a], &sx, &sy), vi_at(b, l2 * 4096 / vi_len[b], &ex, &ey);
        const int8_t *c = vi_pt[vi_edge[b][0]];
        int           u = (f - k * VI_SHOT) * 256 / (VI_SHOT - 2), t = ease(u > 256 ? 256 : u);
        cx = sx + ((c[0] * 16 + ex) / 2 - sx) * t / 256, cy = sy + ((c[1] * 16 + ey) / 2 - sy) * t / 256;
    }
    if (f < out0) zoom = VI_ZOOM; // close-up
    else {
        if (f < fill0) { // pulling back from where the last close-up ended
            int s = ease((f - out0) * 256 / VI_OUT);
            zoom = VI_ZOOM + (256 - VI_ZOOM) * s / 256, cx = cx * (256 - s) / 256, cy = cy * (256 - s) / 256;
        } else
            cx = cy = 0; // fully pulled back
        for (int e = 0; e < VI_NE; e++) { // every piece grows out to its whole edge
            int p = (f - out0 - e * 2) * 4096 / 12;
            p = p < 0 ? 0 : p > 4096 ? 4096 : p;
            lo[e] -= lo[e] * p >> 12, hi[e] += (4096 - hi[e]) * p >> 12;
        }
    }
    memset(cv, 0, sizeof(cv));
    if (f >= fill0) { // the gradient: dense at the top, thinning down like a sunset; a sheen now and then
        int a = f - fill0, level0 = a < VI_FILL ? a : VI_FILL, sweep = (a - VI_FILL) % (VI_HOLD / 2) - 10;
        if (f >= clear0) level0 = VI_FILL - (f - clear0) * VI_FILL / VI_CLEAR;
        for (int r = 32; r < 96; r++) {
            int      level = level0 * (14 - (r - 32) * 12 / 64) / VI_FILL;
            uint32_t m     = vi_mask[r] & dither_mask(r, level);
            if (a >= VI_FILL && f < clear0)
                for (int c = 0; c < W; c++)
                    if ((unsigned)(c + (r - 32) / 3 - sweep) < 3) m ^= vi_mask[r] & 1u << c;
            cv[r] |= m;
        }
    }
    int dash = f >= clear0 ? 1 + (f - clear0) / 3 : 1; // the outline breaks up as it clears
    for (int e = 0; e < VI_NE; e++) {
        if (hi[e] <= lo[e]) continue;
        int x0, y0, x1, y1;
        vi_at(e, lo[e], &x0, &y0), vi_at(e, hi[e], &x1, &y1);
        int c0 = 256 + (x0 - cx) * zoom / 256, r0 = 1024 + (y0 - cy) * zoom / 256, c1 = 256 + (x1 - cx) * zoom / 256, r1 = 1024 + (y1 - cy) * zoom / 256;
        iline(c0, r0, c1, r1, dash);
        if (zoom > 512) iline(c0 + 16, r0, c1 + 16, r1, dash), iline(c0, r0 + 16, c1, r1 + 16, dash); // a heavier line up close
    }
    if (f < out0 && f % VI_SHOT < VI_SHOT - 4) { // the pen
        int c = (256 + (px - cx) * zoom / 256 + 8) >> 4, r = (1024 + (py - cy) * zoom / 256 + 8) >> 4;
        for (int dr = -1; dr <= 1; dr++)
            for (int dc = -1; dc <= 1; dc++) set(c + dc, r + dr);
    }
}

void idle_scene_shooter(const idle_in_t *in); // screens/shooter.c
void idle_scene_skyscraper(const idle_in_t *in); // screens/skyscraper.c
void idle_scene_shishiodoshi(const idle_in_t *in); // screens/shishiodoshi.c
void idle_scene_candle(const idle_in_t *in); // screens/candle.c
void idle_scene_cat(const idle_in_t *in); // screens/cat.c
void idle_scene_ecg(const idle_in_t *in); // screens/ecg.c
void idle_scene_bounce(const idle_in_t *in); // screens/bounce.c
void idle_scene_ramen(const idle_in_t *in); // screens/ramen.c
void idle_scene_boot(const idle_in_t *in); // screens/boot.c
void idle_scene_antfarm(const idle_in_t *in); // screens/antfarm.c
void idle_scene_knitting(const idle_in_t *in); // screens/knitting.c
void idle_scene_aquarium(const idle_in_t *in); // screens/aquarium.c
void idle_scene_balanced(const idle_in_t *in); // screens/balanced.c
void idle_scene_likethat(const idle_in_t *in); // screens/likethat.c
void idle_scene_ddd(const idle_in_t *in); // screens/ddd.c
void idle_scene_loveoptions(const idle_in_t *in); // screens/loveoptions.c
void idle_scene_abracadabra(const idle_in_t *in); // screens/abracadabra.c
void idle_scene_pendulum(const idle_in_t *in); // screens/pendulum.c
void idle_scene_itzycakedancepracticek(const idle_in_t *in); // screens/itzycakedancepracticek.c

// Screens switched off in idle_rotation.h are left out of the firmware: the switches are constants, so the
// compiler drops the call, and with it the screen's code and pictures. The desktop previews build them all.
#ifdef IDLE_ALL_SCREENS
#    define BUILT_IN(id) true
#else
#    include <idle_rotation.h> // <>: a keyboard that shares these files has its own
#    define BUILT_IN(id) idle_screen_on[id]
#    define PLUS_ON(id) +idle_screen_on[id]
void two_mega_screens(void) __attribute__((error("only one mega screen fits (IDLE_MEGA in idle_screens.h): switch the others off in idle_rotation.h")));
#endif
#define SCREEN(id, draw) \
    case id: \
        if (BUILT_IN(id)) draw(in); \
        break

bool idle_playing = false;

void idle_render(uint8_t screen, const idle_in_t *in, uint8_t *raw) {
#if !defined(IDLE_ALL_SCREENS) && !defined(IDLE_MEGAS_FIT) // (a keyboard with more space says so in its config.h)
    if (0 IDLE_MEGA(PLUS_ON) > 1) two_mega_screens(); // stops the build
#endif
    idle_playing = false; // unless the screen says so
    keystats_track(in); // every frame, whichever screen is up
    memset(cv, 0, sizeof(cv)); // stays blank if the screen isn't built in
    switch (screen) {
        SCREEN(IDLE_ECHO, screen_echo);
        SCREEN(IDLE_TRAIN, screen_train);
        SCREEN(IDLE_SYNTH, screen_synth);
        SCREEN(IDLE_NEON, screen_neon);
        SCREEN(IDLE_RAIN, screen_rain);
        SCREEN(IDLE_HANKO, screen_hanko);
        SCREEN(IDLE_REACTIVE, screen_reactive);
        SCREEN(IDLE_CASSETTE, screen_cassette);
        SCREEN(IDLE_DAY, screen_day);
        SCREEN(IDLE_SAKURA, screen_sakura);
        SCREEN(IDLE_LAVA, screen_lava);
        SCREEN(IDLE_SCOPE, screen_scope);
        SCREEN(IDLE_PACHINKO, screen_pachinko);
        SCREEN(IDLE_WANTED, screen_wanted);
        SCREEN(IDLE_MISSION, screen_mission);
        SCREEN(IDLE_DRIVE, screen_drive);
        SCREEN(IDLE_SKYLINE, screen_skyline);
        SCREEN(IDLE_POND, screen_pond);
        SCREEN(IDLE_FIREWORKS, screen_fireworks);
        SCREEN(IDLE_SAND, screen_sand);
        SCREEN(IDLE_WARP, screen_warp);
        SCREEN(IDLE_TAPE, screen_tape);
        SCREEN(IDLE_SEISMO, screen_seismo);
        SCREEN(IDLE_SODA, screen_soda);
        SCREEN(IDLE_STORM, screen_storm);
        SCREEN(IDLE_SCRATCH, screen_scratch);
        SCREEN(IDLE_GARDEN, screen_garden);
        SCREEN(IDLE_SNOW, screen_snow);
        SCREEN(IDLE_BLOCKS, screen_kana3d);
        SCREEN(IDLE_TERRAIN, screen_terrain);
        SCREEN(IDLE_TORII, screen_torii);
        SCREEN(IDLE_KAI, screen_kai3d);
        SCREEN(IDLE_LANTERNS, screen_lanterns);
        SCREEN(IDLE_CRANE, screen_crane);
        SCREEN(IDLE_BALLBOX, screen_ballbox);
        SCREEN(IDLE_HEATMAP, screen_heatmap);
        SCREEN(IDLE_STATS, screen_stats);
        SCREEN(IDLE_FLOCK, screen_flock);
        SCREEN(IDLE_LIFE, screen_life);
        SCREEN(IDLE_VI, screen_vi);
        SCREEN(IDLE_SHOOTER, idle_scene_shooter);
        SCREEN(IDLE_SKYSCRAPER, idle_scene_skyscraper);
        SCREEN(IDLE_SHISHI, idle_scene_shishiodoshi);
        SCREEN(IDLE_CANDLE, idle_scene_candle);
        SCREEN(IDLE_CAT, idle_scene_cat);
        SCREEN(IDLE_ECG, idle_scene_ecg);
        SCREEN(IDLE_BOUNCE, idle_scene_bounce);
        SCREEN(IDLE_RAMEN, idle_scene_ramen);
        SCREEN(IDLE_BOOT, idle_scene_boot);
        SCREEN(IDLE_ANTFARM, idle_scene_antfarm);
        SCREEN(IDLE_KNITTING, idle_scene_knitting);
        SCREEN(IDLE_AQUARIUM, idle_scene_aquarium);
        SCREEN(IDLE_BALANCED, idle_scene_balanced);
        SCREEN(IDLE_LIKETHAT, idle_scene_likethat);
        SCREEN(IDLE_DDD, idle_scene_ddd);
        SCREEN(IDLE_LOVEOPTIONS, idle_scene_loveoptions);
        SCREEN(IDLE_ABRACADABRA, idle_scene_abracadabra);
        SCREEN(IDLE_PENDULUM, idle_scene_pendulum);
        SCREEN(IDLE_CHIIKAWA, screen_chiikawa);
        SCREEN(IDLE_ITZYCAKEDANCEPRACTICEK, idle_scene_itzycakedancepracticek);
    }
    memset(raw, 0, IDLE_BUF_SIZE);
    for (int r = 0; r < H; r++) {
        uint32_t v = cv[r];
        for (int c = 0; c < W; c++)
            if (v >> c & 1) {
                int y = 31 - c;
                raw[(y >> 3) * 128 + r] |= (uint8_t)(1u << (y & 7));
            }
    }
}
