// Right-screen idle screens. See idle_screens.h.
//
// Everything is drawn on an upright canvas (the view from your seat, 32 wide x 128 tall):
// one uint32_t per row, bit c = column c (0 = left). That makes sliding, masking and
// echoes simple bit operations. The canvas is converted to the panel's raw layout at the end.
#include "idle_screens.h"
#include "idle_art.h"
#include <string.h>

#define W 32
#define H 128
#define FRAME_MS 50

static uint32_t cv[H];   // the canvas
static uint32_t logo[H]; // the katakana logo, upright (face in rows 0..32, ランドルフ below)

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

// ---------------------------------------------------------------- entry points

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

void idle_render(uint8_t screen, const idle_in_t *in, uint8_t *raw) {
    switch (screen) {
        case IDLE_ECHO: screen_echo(in); break;
        case IDLE_TRAIN: screen_train(in); break;
        case IDLE_SYNTH: screen_synth(in); break;
        case IDLE_NEON: screen_neon(in); break;
        case IDLE_RAIN: screen_rain(in); break;
        case IDLE_HANKO: screen_hanko(in); break;
        case IDLE_REACTIVE: screen_reactive(in); break;
        default: screen_chiikawa(in); break;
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
