// Retro boot: a tiny POST screen (memory count, device checks, progress bar), then the picture
// collapses like an old CRT switching off and the ランドルフ logo powers on, wobbles and settles.
// Typing pushes the boot along (every key skips it ahead). Holds the logo, then reboots.
#include "art.h"

static void num3(char *s, int v, char unit) { // like "%3d" plus a unit, without printf
    s[0] = v >= 100 ? (char)('0' + v / 100) : ' ', s[1] = v >= 10 ? (char)('0' + v / 10 % 10) : ' ', s[2] = (char)('0' + v % 10);
    s[3] = unit, s[4] = 0;
}

#define CH_MS 40       // boot-clock ms per typed character
#define KEY_BOOST 220  // boot-clock ms skipped per keypress
#define BOOT_END 13000 // boot clock when the screen switches off
#define HOLD_MS 5000   // how long the logo stays before the reboot

enum { BOOT, OFF, ON, HOLD, OFF2 };
static int phase, bt, pt; // phase, boot clock, ms into the current phase
static uint32_t tt;       // frozen clock (only runs while awake)
static uint32_t src[H];
static bool resting;     // at rest: finish the line being typed and show a steady cursor, then hold still

static void glyph(int r, int c, char ch) {
    if (ch < 32 || ch > 127) return;
    uint16_t g = font35[ch - 32];
    for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if (g >> (14 - y * 3 - x) & 1) px(r + y, c + x);
}
static void text(int r, int i0, const char *s, int n) { for (int i = 0; s[i] && i < n; i++) glyph(r, 1 + 4 * (i0 + i), s[i]); }
static int typed(int start, int len) { int n = resting ? len : (bt - start) / CH_MS + 1; return bt < start ? 0 : n > len ? len : n; }

// progress bar with stalls, like a real one: (boot ms from bar start, permille)
static const int16_t bar_pts[][2] = {{0, 0}, {350, 170}, {800, 200}, {1100, 430}, {1450, 450}, {1900, 690}, {2400, 720}, {2750, 940}, {3000, 1000}};
static int bar_p(int x) {
    if (x <= 0) return 0;
    for (int i = 1; i < 9; i++) if (x < bar_pts[i][0])
        return bar_pts[i - 1][1] + (bar_pts[i][1] - bar_pts[i - 1][1]) * (x - bar_pts[i - 1][0]) / (bar_pts[i][0] - bar_pts[i - 1][0]);
    return 1000;
}

static void draw_boot(void) {
    int cr_ = -1, cc_ = 0; // where the cursor sits (row, char index)
    bool busy = resting;   // something is printing right now: steady cursor instead of blinking
#define LINE(r, start, s) do { int n_ = typed(start, (int)strlen(s)); text(r, 0, s, n_); if (bt >= start) cr_ = r, cc_ = n_, busy |= n_ < (int)strlen(s); } while (0)
    if (bt >= 300) { // header bar (inverse) and the setup hint at the bottom
        for (int r = 0; r < 7; r++) cv[r] = 0xFFFFFFFFu;
        uint32_t keep[7]; memcpy(keep, cv, sizeof keep);
        memset(cv, 0, 7 * 4); text(1, 0, "KB BIOS", 7);
        for (int r = 0; r < 7; r++) cv[r] = keep[r] & ~cv[r];
        text(122, 0, "F2 SETUP", 8);
    }
    LINE(10, 600, "RP2040");
    LINE(16, 1000, "133 MHZ");
    LINE(25, 1500, "MEMORY");
    if (bt >= 1900) { // memory count, 4K at a time
        int k = (bt - 1900) * 640 / 2400; if (k > 640) k = 640; k &= ~3;
        char s[8]; num3(s, k, 'K');
        text(31, 0, s, 4); cr_ = 31, cc_ = 4, busy |= bt < 4400;
        if (bt >= 4400) text(31, 4, " OK", 3), cc_ = 7;
    }
    static const char *dev[4] = {"KEYS", "OLED", "USB", "LINK"};
    for (int d = 0; d < 4; d++) {
        int st = 4800 + d * 750, r = 40 + d * 6, L = (int)strlen(dev[d]);
        if (bt < st) break;
        int n = typed(st, L); text(r, 0, dev[d], n); cr_ = r, cc_ = n, busy |= bt < st + 650;
        for (int i = L; i < 6; i++) if (bt >= st + 220 + (i - L) * 140) glyph(r, 1 + 4 * i, '.'), cc_ = i + 1;
        if (bt >= st + 650) text(r, 6, "OK", 2), cc_ = 8;
    }
    LINE(67, 7900, "LOADING");
    if (bt >= 8200) { // progress bar and percentage
        for (int c = 1; c <= 30; c++) px(74, c), px(80, c);
        for (int r = 74; r <= 80; r++) px(r, 1), px(r, 30);
        int p = bar_p(bt - 8200), w = p * 26 / 1000;
        for (int r = 76; r <= 78; r++) for (int c = 3; c < 3 + w; c++) px(r, c);
        char s[8]; num3(s, p / 10, '%');
        text(84, 2, s, 4); cr_ = -1;
    }
    LINE(95, 11300, "READY");
    if (bt >= 11800) text(104, 0, "C>", 2), cr_ = 104, cc_ = 2;
    // cursor: solid while characters are arriving, blinking while it waits
    if (cr_ >= 0 && cc_ < 8 && (busy || ((tt / 330) & 1) == 0))
        for (int r = cr_; r < cr_ + 5; r++) for (int c = 1 + 4 * cc_; c < 4 + 4 * cc_; c++) px(r, c);
    if (bt < 600) for (int r = 10; r < 15; r++) if (resting || ((tt / 330) & 1) == 0) cv[r] |= 0xEu; // lone cursor before anything
#undef LINE
}

static int ease_in(int t) { return t * t >> 8; }               // 0..256
static int ease_out(int t) { return 256 - ((256 - t) * (256 - t) >> 8); }
static void squash(int s) { // scale src vertically about the middle by s/256 into cv (rows OR together when squeezed)
    memset(cv, 0, sizeof cv);
    if (s <= 256) {
        for (int y = 0; y < H; y++) { int r = 64 + (((y - 64) * s + 128 * 256) >> 8) - 128; if (r >= 0 && r < H) cv[r] |= src[y]; }
    } else {
        for (int r = 0; r < H; r++) { int y = 64 + (((r - 64) * 256 + 1024 * s) / s) - 1024; if (y >= 0 && y < H) cv[r] = src[y]; }
    }
}
static void hline(int w) { // centred bright line, w px wide, 2 rows
    memset(cv, 0, sizeof cv);
    uint32_t m = 0; for (int c = 16 - w / 2; c < 16 - w / 2 + w; c++) if (c >= 0 && c < W) m |= 1u << c;
    cv[63] = cv[64] = m;
}
// CRT switching off: squash to a line, shrink to a dot, fade. Returns true when finished.
static bool crt_off(int p) {
    if (p < 280) squash(256 - 252 * ease_in(p * 256 / 280) / 256);
    else if (p < 460) hline(32 - 30 * ease_in((p - 280) * 256 / 180) / 256);
    else if (p < 560) memset(cv, 0, sizeof cv), cv[63] = cv[64] = 3u << 15;
    else if (p < 680) memset(cv, 0, sizeof cv), cv[64] = 1u << 16;
    else memset(cv, 0, sizeof cv);
    return p >= 900;
}
// CRT switching on with the logo: dot -> line -> opens up past full height, springs back, wobbles.
static void crt_on(int p) {
    memcpy(src, logo, sizeof src);
    if (p < 80) memset(cv, 0, sizeof cv), cv[64] = 1u << 16;
    else if (p < 260) hline(2 + 30 * ease_out((p - 80) * 256 / 180) / 256);
    else if (p < 560) squash(4 + 280 * ease_out((p - 260) * 256 / 300) / 256);
    else if (p < 900) squash(284 - 28 * ease(((p - 560) * 256) / 340) / 256);
    else {
        memcpy(cv, logo, sizeof cv);
        int left = 1300 - p; // sync wobble: a few rows slip sideways, fewer each frame
        if (left > 0) for (int r = 0; r < H; r++) {
            uint32_t h = hash(r * 977 + p / 50);
            if ((int)(h % 400) < left / 3) cv[r] = sh(cv[r], (h >> 12) & 1 ? 1 : -1);
        }
    }
}

static void scene(const in_t *in) {
    static uint32_t last_t; static bool ready;
    if (!ready || in->t < last_t) phase = BOOT, bt = pt = 0, tt = 0, ready = true;
    last_t = in->t;
    resting = in->rest;
    if (!in->rest) {
        tt += 50, pt += 50;
        if (phase == BOOT) { bt += 50 + in->nkeys * KEY_BOOST; if (bt >= BOOT_END) phase = OFF, pt = 0, bt = BOOT_END; }
        else if (phase == OFF && pt >= 900) phase = ON, pt = 0;
        else if (phase == ON && pt >= 1300) phase = HOLD, pt = 0;
        else if (phase == HOLD && pt >= HOLD_MS) phase = OFF2, pt = 0;
        else if (phase == OFF2 && pt >= 900) phase = BOOT, pt = 0, bt = 0;
    }
    switch (phase) {
    case BOOT: draw_boot(); break;
    case OFF: draw_boot(); memcpy(src, cv, sizeof src); crt_off(pt); break;
    case ON: crt_on(pt); break;
    case HOLD: memcpy(cv, logo, sizeof cv); break;
    case OFF2: memcpy(src, logo, sizeof src); crt_off(pt); break;
    }
}
