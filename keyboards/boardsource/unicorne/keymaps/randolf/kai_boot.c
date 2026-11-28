// 開 boot animation for Kai. See kai_boot.h.
//
// Everything is drawn in the upright view you see from your seat: 32 wide x 128 tall.
// 開 is hand-drawn as 2px strokes (polylines) in stroke order, so the left and right
// halves of 門 can be moved separately as the gate's two doors.
#include "kai_boot.h"
#include <string.h>

#define W 32
#define H 128

// ---- timeline (ms) ----
#define T_BLANK 300    // dark screen
#define T_FADE 400     // closed gate fades in (dithered)
#define T_CLOSED 700   // hold, doors shut
#define T_OPEN 630     // doors slide apart, 开 behind them
#define T_REVEAL 500   // just 开
#define T_RETURN 400   // the frame (without doors) closes back in -> 開
#define T_STEP 70      // "Kai" rises from the bottom one echo per step...
#define T_FLASH 60     // ...lands solid with a flash
#define T_SETTLE 300   // pause before the light
#define T_SHINE 1000   // a band of light sweeps diagonally down the whole screen
#define T_AFTER 300    // pause before the zoom
#define T_ZOOM 650     // camera rushes in past the name
#define T_ARRIVE 750   // the normal screen grows from the horizon into place
#define T_OVERLAP 250  // ...starting this long before the zoom is over
#define T_OUTRO (T_ZOOM + T_ARRIVE - T_OVERLAP)
#define T_RISE (T_STEP * (N_RISE - 1))
#define T_NAME_ALL (T_RISE + T_FLASH + T_SETTLE + T_SHINE + T_AFTER)

// Vanishing point for the zoom (upright col, row): the pocket above the "a", under K's arm.
#define FOCUS_C 19
#define FOCUS_R 61
#define ZOOM_MAX 48 // how far the camera gets (x magnification) before KAI is gone
#define HORIZON 4   // starting size of the arriving screen (/256 of full size)

// brush style (KAI_BOOT_BRUSH): 開 is written stroke by stroke instead of the gate opening
#define B_BLANK 400     // dark screen
#define B_MS_PER_PX 8   // brush speed along a stroke
#define B_MIN_STROKE 90 // even short strokes take this long
#define B_LIFT 90       // pause between strokes, brush lifted
#define B_DONE 500      // hold the finished character before the name

#define GY 14       // top row of the glyph
#define DOOR_TRAVEL 18 // how far each door slides out (px)

// ---- 開 strokes, in stroke order: 門 left (1-4), 門 right (5-8), 开 (9-12) ----
enum { PART_L, PART_R, PART_K };
typedef struct {
    uint8_t part, n;
    int8_t  pts[4][2]; // (x, y) relative to (0, GY)
} stroke_t;

static const stroke_t strokes[] = {
    {PART_L, 2, {{3, 1}, {3, 31}}},                  // left post
    {PART_L, 3, {{3, 1}, {13, 1}, {13, 12}}},        // top + side of left box
    {PART_L, 2, {{4, 6}, {12, 6}}},                  // inner bar
    {PART_L, 2, {{4, 12}, {12, 12}}},                // bottom bar
    {PART_R, 2, {{18, 1}, {18, 12}}},                // right box, left side
    {PART_R, 4, {{18, 1}, {28, 1}, {28, 31}, {25, 29}}}, // top + long right post with hook
    {PART_R, 2, {{19, 6}, {27, 6}}},                 // inner bar
    {PART_R, 2, {{19, 12}, {27, 12}}},               // bottom bar
    {PART_K, 2, {{9, 17}, {22, 17}}},                // 开 top bar
    {PART_K, 2, {{7, 22}, {24, 22}}},                // 开 long bar
    {PART_K, 4, {{13, 17}, {13, 24}, {12, 27}, {9, 30}}}, // 丿 sweep
    {PART_K, 2, {{19, 17}, {19, 30}}},               // 丨
};
#define N_STROKES (sizeof(strokes) / sizeof(strokes[0]))

// "Kai" in Brush Script, 26x13 (bit c = column c), drawn at NAME_X.
static const uint32_t name_rows[] = {
    0x00041F0, // ....#####.....#...........
    0x00031FE, // .########...##............
    0x2001D1F, // #####...#.###............#
    0x2000787, // ###....####..............#
    0x00001C0, // ......###.................
    0x18F0070, // ....###.........####...##.
    0x0CF8030, // ....##.........#####..##..
    0x0ECC070, // ....###.......##..##.###..
    0x06660F8, // ...#####.....##..##..##...
    0x36723CC, // ..##..####...#..###..##.##
    0x1EEE706, // .##.....###..###.###.####.
    0x0464E02, // .#.......###..#..##...#...
    0x0000800, // ...........#..............
};
#define NAME_H (sizeof(name_rows) / sizeof(name_rows[0]))
#define NAME_X 3
#define NAME_TOP 58 // where the solid name lands
// Where "Kai" stops on its way up (offset below NAME_TOP); each stop leaves an echo.
static const uint8_t rise[] = {56, 44, 33, 23, 14, 6, 0};
#define N_RISE (sizeof(rise) / sizeof(rise[0]))

// ---- pixels ----
static uint8_t *out;
static bool     flip;

static void px(int c, int r, bool on) { // upright column c (0..31), row r (0..127)
    if (c < 0 || c >= W || r < 0 || r >= H) return;
    int x = flip ? 127 - r : r;
    int y = flip ? c : 31 - c;
    uint8_t bit = (uint8_t)(1u << (y & 7));
    if (on)
        out[(y >> 3) * 128 + x] |= bit;
    else
        out[(y >> 3) * 128 + x] &= (uint8_t)~bit;
}

static void dot(int c, int r) { // 2x2 brush
    px(c, r, true), px(c + 1, r, true), px(c, r + 1, true), px(c + 1, r + 1, true);
}

static int iabs(int v) { return v < 0 ? -v : v; }

static int rdiv(int a, int n) { // a / n rounded to nearest (n > 0)
    return a >= 0 ? (a + n / 2) / n : -((-a + n / 2) / n);
}

// Draw one stroke shifted sideways by dx, stopping after `limit` brush positions
// (limit < 0 draws all of it). Returns how many positions the whole stroke has.
static int draw_stroke(const stroke_t *st, int dx, int limit) {
    int count = 0;
    for (int i = 0; i + 1 < st->n; i++) {
        int x0 = st->pts[i][0], y0 = st->pts[i][1], x1 = st->pts[i + 1][0], y1 = st->pts[i + 1][1];
        int n = iabs(x1 - x0) > iabs(y1 - y0) ? iabs(x1 - x0) : iabs(y1 - y0);
        if (n == 0) n = 1;
        for (int k = i ? 1 : 0; k <= n; k++, count++) // segments share their joining point
            if (limit < 0 || count < limit) dot(x0 + rdiv((x1 - x0) * k, n) + dx, y0 + rdiv((y1 - y0) * k, n) + GY);
    }
    return count;
}

// Draw the strokes of one part, shifted sideways by dx.
static void draw_part(uint8_t part, int dx) {
    for (unsigned s = 0; s < N_STROKES; s++)
        if (strokes[s].part == part) draw_stroke(&strokes[s], dx, -1);
}

#ifndef KAI_BOOT_BRUSH // gate-only helpers
// The closed doors: solid panels under the gate's boxes, with a seam and two handles.
static void draw_doors(int dl, int dr) {
    for (int side = 0; side < 2; side++) {
        int x0 = side ? 17 : 6, x1 = side ? 26 : 15, hx = side ? 18 : 13, d = side ? dr : dl;
        for (int r = GY + 15; r < GY + 31; r++)
            for (int c = x0; c <= x1; c++) {
                bool handle = (c == hx || c == hx + 1) && r >= GY + 21 && r <= GY + 24;
                px(c + d, r, !handle);
            }
    }
}
#endif

static bool name_px(int c, int r) { // is (c, r) part of "Kai" placed with its top at row 0?
    c -= NAME_X;
    return r >= 0 && r < (int)NAME_H && c >= 0 && c < 32 && (name_rows[r] >> c & 1);
}

// One copy of "Kai" with its top at row `top`: first clear a 1px margin around it so it
// covers the copies below, then draw it solid, or as an echo (just its bottom edge).
static void draw_kai_copy(int top, bool solid) {
    for (int r = -1; r <= (int)NAME_H; r++)
        for (int c = 0; c < W; c++) {
            bool near = false;
            for (int dr = -1; dr <= 1 && !near; dr++)
                for (int dc = -1; dc <= 1 && !near; dc++) near = name_px(c + dc, r + dr);
            if (near) px(c, top + r, false);
        }
    for (int r = 0; r <= (int)NAME_H; r++)
        for (int c = 0; c < W; c++) {
            bool on = solid ? name_px(c, r) : (name_px(c, r - 1) && !name_px(c, r));
            if (on) px(c, top + r, true);
        }
}

// "Kai" at stop `last`, solid, with echoes at the stops below it (bottom first, so
// higher copies cover lower ones).
static void draw_rise(int last) {
    for (int i = 0; i <= last; i++) draw_kai_copy(NAME_TOP + rise[i], i == last);
}

// smoothstep on t in [0, 256] -> [0, 256]
static int ease(int t) { return t * t * (768 - 2 * t) / 65536; }

// Ordered-dither threshold (0..15), for the fade-in and the soft edges of the light.
static uint8_t bayer(int c, int r) {
    static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return m[r & 3][c & 3];
}

static bool getpx(const uint8_t *b, int c, int r) { // upright pixel of a raw buffer
    if (c < 0 || c >= W || r < 0 || r >= H) return false;
    int x = flip ? 127 - r : r;
    int y = flip ? c : 31 - c;
    return b[(y >> 3) * 128 + x] >> (y & 7) & 1;
}

static int fdiv(int a, int n) { // a / n rounded down (n > 0)
    return a >= 0 ? a / n : -((-a + n - 1) / n);
}

// Camera zoom (scale s/256 around the focus point) of src, ORed into the frame.
// Zooming in samples back into src; shrinking pushes each lit pixel forward, so a
// small, faraway screen stays solid instead of breaking up.
static void zoom_into(const uint8_t *src, int s) {
    if (s >= 256) {
        for (int r = 0; r < H; r++)
            for (int c = 0; c < W; c++)
                if (getpx(src, FOCUS_C + fdiv((c - FOCUS_C) * 256, s), FOCUS_R + fdiv((r - FOCUS_R) * 256, s))) px(c, r, true);
    } else {
        for (int r = 0; r < H; r++)
            for (int c = 0; c < W; c++)
                if (getpx(src, c, r)) px(FOCUS_C + fdiv((c - FOCUS_C) * s, 256), FOCUS_R + fdiv((r - FOCUS_R) * s, 256), true);
    }
}

#ifdef KAI_BOOT_BRUSH
static uint32_t stroke_ms(unsigned s) { // limit 0 just measures the stroke, drawing nothing
    uint32_t ms = (uint32_t)draw_stroke(&strokes[s], 0, 0) * B_MS_PER_PX;
    return ms < B_MIN_STROKE ? B_MIN_STROKE : ms;
}

static uint32_t brush_ms(void) { // time spent writing all 12 strokes
    uint32_t ms = 0;
    for (unsigned s = 0; s < N_STROKES; s++) ms += stroke_ms(s) + B_LIFT;
    return ms;
}
#endif

uint32_t kai_boot_length(void) {
#ifdef KAI_BOOT_BRUSH
    return B_BLANK + brush_ms() + B_DONE + T_NAME_ALL + T_OUTRO;
#else
    return T_BLANK + T_FADE + T_CLOSED + T_OPEN + T_REVEAL + T_RETURN + T_NAME_ALL + T_OUTRO;
#endif
}

// The light: a diagonal band whose leading edge is at `pos` (along r + c). Lit pixels
// inside the bright core turn dark and dark ones light, so the band reads as a glint
// with the artwork cut out of it; dithered edges soften it, and a thin second line follows.
static void shine(uint8_t *buf, int pos) {
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++) {
            int  d  = pos - (r + c / 2); // slanted band, moving down the screen as pos grows
            bool on = getpx(buf, c, r);
            if (d >= 2 && d < 6)
                px(c, r, !on); // bright core
            else if ((d >= 0 && d < 2) || (d >= 6 && d < 9))
                px(c, r, on || bayer(c, r) < 5); // soft edges
            else if (d == 12)
                px(c, r, !on); // trailing glint
        }
}

// Shared ending: "Kai" rises in with its echoes and lands under the finished 開, a light
// passes over, then the camera zooms in past the name and the normal screen (dest)
// comes in from the horizon.
static void finish(uint8_t *buf, const uint8_t *dest, uint32_t t) {
    draw_part(PART_L, 0), draw_part(PART_R, 0), draw_part(PART_K, 0);
    if (t < T_RISE) {
        draw_rise((int)(t / T_STEP));
        return;
    }
    t -= T_RISE;

    draw_rise(N_RISE - 1);
    if (t < T_FLASH) { // landing flash: the solid name's block lights up
        for (int r = -1; r <= (int)NAME_H; r++)
            for (int c = 0; c < W; c++) {
                bool near = false;
                for (int dr = -1; dr <= 1 && !near; dr++)
                    for (int dc = -1; dc <= 1 && !near; dc++) near = name_px(c + dc, r + dr);
                if (near) px(c, NAME_TOP + r, true);
            }
        return;
    }
    t -= T_FLASH;
    if (t < T_SETTLE) return;
    t -= T_SETTLE;
    if (t < T_SHINE) { // sweeps from above the top-left to past the bottom-right
        int from = -12, to = H + W / 2 + 14;
        shine(buf, from + (to - from) * ease((int)(t * 256 / T_SHINE)) / 256);
        return;
    }
    t -= T_SHINE;
    if (t < T_AFTER) return;
    t -= T_AFTER;

    static uint8_t kai[KAI_BOOT_BUF_SIZE];
    memcpy(kai, buf, sizeof(kai));
    memset(buf, 0, KAI_BOOT_BUF_SIZE);

    if (t < T_ZOOM) { // accelerating zoom: 1x -> ZOOM_MAX x
        int u = (int)(t * 256 / T_ZOOM);
        zoom_into(kai, 256 + (ZOOM_MAX - 1) * (u * u / 256 * u / 256));
    }
    uint32_t arrive = T_ZOOM - T_OVERLAP;
    if (t >= arrive) { // ease out: fast from the horizon, settling into place
        int v = (int)((t - arrive) * 256 / T_ARRIVE), left = 256 - v;
        int e = 256 - left * left / 256 * left / 256;
        zoom_into(dest, HORIZON + (256 - HORIZON) * e / 256);
    }
}

#ifdef KAI_BOOT_BRUSH
bool kai_boot_render(uint8_t *buf, const uint8_t *dest, uint32_t t, bool flipped) {
    if (t >= kai_boot_length()) return false;
    out  = buf;
    flip = flipped;
    memset(buf, 0, KAI_BOOT_BUF_SIZE);

    if (t < B_BLANK) return true;
    t -= B_BLANK;

    for (unsigned s = 0; s < N_STROKES; s++) { // finished strokes, then the one being written
        uint32_t ms = stroke_ms(s);
        if (t < ms) {
            int total = draw_stroke(&strokes[s], 0, 0);
            draw_stroke(&strokes[s], 0, 1 + (int)(t * (uint32_t)total / ms));
            return true;
        }
        draw_stroke(&strokes[s], 0, -1);
        t -= ms;
        if (t < B_LIFT) return true;
        t -= B_LIFT;
    }
    if (t < B_DONE) return true;
    t -= B_DONE;

    memset(buf, 0, KAI_BOOT_BUF_SIZE);
    finish(buf, dest, t);
    return true;
}
#else
bool kai_boot_render(uint8_t *buf, const uint8_t *dest, uint32_t t, bool flipped) {
    if (t >= kai_boot_length()) return false;
    out  = buf;
    flip = flipped;
    memset(buf, 0, KAI_BOOT_BUF_SIZE);

    if (t < T_BLANK) return true;
    t -= T_BLANK;

    if (t < T_FADE + T_CLOSED) { // closed gate, fading in
        draw_part(PART_L, 0), draw_part(PART_R, 0), draw_doors(0, 0);
        if (t < T_FADE) {
            int level = (int)(t * 16 / T_FADE); // 0..15
            for (int r = 0; r < H; r++)
                for (int c = 0; c < W; c++)
                    if (bayer(c, r) > level) px(c, r, false);
        }
        return true;
    }
    t -= T_FADE + T_CLOSED;

    if (t < T_OPEN) { // doors slide apart
        int d = ease((int)(t * 256 / T_OPEN)) * DOOR_TRAVEL / 256;
        draw_part(PART_K, 0);
        draw_part(PART_L, -d), draw_part(PART_R, d), draw_doors(-d, d);
        return true;
    }
    t -= T_OPEN;

    if (t < T_REVEAL) {
        draw_part(PART_K, 0);
        return true;
    }
    t -= T_REVEAL;

    if (t < T_RETURN) { // frame comes back without its doors
        int left = 256 - (int)(t * 256 / T_RETURN);
        int d    = left * left / 256 * DOOR_TRAVEL / 256;
        draw_part(PART_K, 0), draw_part(PART_L, -d), draw_part(PART_R, d);
        return true;
    }
    t -= T_RETURN;

    finish(buf, dest, t);
    return true;
}
#endif
