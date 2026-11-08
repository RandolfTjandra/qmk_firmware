// Cyberpunk-style glitch effect for a 128x32 raw OLED buffer.
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.
//
// Both screens are mounted vertically, so the glitches are done in the upright
// (portrait, 32 wide x 128 tall) view you see from your seat: slices of the
// screen slip sideways like a bad video signal, whatever the content's orientation.
// In the raw buffer an upright row is one panel column (32 bits spread over the 4
// pages), and "sideways" in the upright view is a shift along that column.
#include "glitch.h"
#include <string.h>

#define COLS 128 // upright rows (panel columns)
#define BITS 32  // upright width (panel rows)

static uint32_t rng_state = 0x9e3779b9;

static uint32_t rnd(void) { // xorshift32
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}

static int rnd_range(int lo, int hi) { // inclusive
    return lo + (int)(rnd() % (uint32_t)(hi - lo + 1));
}

static bool chance(int percent) {
    return (int)(rnd() % 100) < percent;
}

static int rnd_dir(int lo, int hi) { // lo..hi pixels, random direction
    return rnd_range(lo, hi) * (chance(50) ? 1 : -1);
}

static uint32_t get_col(const uint8_t *b, int x) {
    return (uint32_t)b[x] | (uint32_t)b[COLS + x] << 8 | (uint32_t)b[2 * COLS + x] << 16 | (uint32_t)b[3 * COLS + x] << 24;
}

static void set_col(uint8_t *b, int x, uint32_t v) {
    b[x]            = (uint8_t)v;
    b[COLS + x]     = (uint8_t)(v >> 8);
    b[2 * COLS + x] = (uint8_t)(v >> 16);
    b[3 * COLS + x] = (uint8_t)(v >> 24);
}

static uint32_t shifted(uint32_t v, int d) { // move pixels sideways (upright view), clipped
    if (d >= BITS || d <= -BITS) return 0;
    return d >= 0 ? v << d : v >> -d;
}

// Slide upright rows [r0, r0 + h) sideways by d pixels.
static void slip(uint8_t *buf, const uint8_t *src, int r0, int h, int d) {
    for (int x = r0; x < r0 + h && x < COLS; x++) set_col(buf, x, shifted(get_col(src, x), d));
}

// OR a sideways-shifted copy of rows [r0, r0 + h) on top: a "chromatic split" ghost.
static void ghost(uint8_t *buf, const uint8_t *src, int r0, int h, int d) {
    for (int x = r0; x < r0 + h && x < COLS; x++) set_col(buf, x, get_col(buf, x) | shifted(get_col(src, x), d));
}

// Cut the whole screen into thin slices, each nudged a little: the "bad signal" look.
static void slice_storm(uint8_t *buf, const uint8_t *src, int max_d) {
    for (int r = 0; r < COLS;) {
        int h = rnd_range(2, 9);
        slip(buf, src, r, h, chance(35) ? 0 : rnd_dir(1, max_d));
        r += h;
    }
}

// Invert a block: upright rows [r0, r0 + h), upright columns [c0, c0 + w).
static void invert_block(uint8_t *buf, int r0, int h, int c0, int w) {
    uint32_t mask = shifted(w >= BITS ? 0xffffffffu : ((1u << w) - 1), c0);
    for (int x = r0; x < r0 + h && x < COLS; x++) set_col(buf, x, get_col(buf, x) ^ mask);
}

// Short horizontal dashes of static (upright view).
static void static_noise(uint8_t *buf, int dashes) {
    for (int i = 0; i < dashes; i++) {
        int      len  = rnd_range(2, 10);
        uint32_t dash = shifted((1u << len) - 1, rnd_range(0, BITS - 2));
        int      x    = rnd_range(0, COLS - 1);
        set_col(buf, x, get_col(buf, x) | dash);
    }
}

// Move upright rows [r0, r0 + h) down the screen by d rows (content shows up out of order).
static void drop_band(uint8_t *buf, const uint8_t *src, int r0, int h, int d) {
    for (int x = r0; x < r0 + h && x < COLS; x++) {
        int sx = x - d;
        set_col(buf, x, (sx >= 0 && sx < COLS) ? get_col(src, sx) : 0);
    }
}

// Break the screen into small blocks; each one stays, gets knocked out of place, or goes missing.
static void shatter(uint8_t *buf, const uint8_t *src, int move_pct, int drop_pct) {
    memset(buf, 0, GLITCH_BUF_SIZE);
    for (int r = 0; r < COLS;) {
        int h  = rnd_range(2, 5);
        int dy = chance(15) ? rnd_dir(1, 2) : 0; // the whole strip can also sag up/down a little
        for (int c = 0; c < BITS;) {
            int w = rnd_range(3, 9);
            if (!chance(drop_pct)) {
                uint32_t mask = shifted(w >= BITS ? 0xffffffffu : ((1u << w) - 1), c);
                int      dx   = chance(move_pct) ? rnd_dir(1, 5) : 0;
                int      dr   = chance(move_pct / 4) ? rnd_dir(1, 3) : dy;
                for (int x = r; x < r + h && x < COLS; x++) {
                    int tx = x + dr;
                    if (tx < 0 || tx >= COLS) continue;
                    set_col(buf, tx, get_col(buf, tx) | shifted(get_col(src, x) & mask, dx));
                }
            }
            c += w;
        }
        r += h;
    }
}

// Light frame: letter edges jitter by a pixel or two.
static void frame_light(uint8_t *buf, const uint8_t *logo) {
    memcpy(buf, logo, GLITCH_BUF_SIZE);
    slice_storm(buf, logo, 2);
    if (chance(30)) slip(buf, logo, rnd_range(0, COLS - 4), rnd_range(2, 6), rnd_dir(2, 4));
}

// Medium frame: bigger slips, a band pushed down the screen, ghosts.
static void frame_medium(uint8_t *buf, const uint8_t *logo) {
    memcpy(buf, logo, GLITCH_BUF_SIZE);
    slice_storm(buf, logo, 3);
    int bands = rnd_range(2, 4);
    for (int i = 0; i < bands; i++) slip(buf, logo, rnd_range(0, COLS - 4), rnd_range(3, 12), rnd_dir(3, 8));
    if (chance(35)) drop_band(buf, logo, rnd_range(0, COLS - 24), rnd_range(8, 24), rnd_dir(4, 14));
    if (chance(30)) ghost(buf, logo, rnd_range(0, COLS - 24), rnd_range(10, 24), rnd_dir(1, 2));
    if (chance(15)) invert_block(buf, rnd_range(0, COLS - 6), rnd_range(2, 5), rnd_range(0, 16), rnd_range(8, 32));
}

// Heavy frame: the picture shatters into displaced and missing blocks, with static.
static void frame_heavy(uint8_t *buf, const uint8_t *logo) {
    if (chance(20)) { // or the whole thing tears and a band lands in the wrong place
        memcpy(buf, logo, GLITCH_BUF_SIZE);
        slip(buf, logo, 0, COLS, rnd_dir(4, 9));
        drop_band(buf, logo, rnd_range(0, COLS - 32), rnd_range(16, 32), rnd_dir(8, 24));
    } else {
        shatter(buf, logo, rnd_range(25, 45), rnd_range(4, 10));
    }
    if (chance(40)) static_noise(buf, rnd_range(3, 8));
}

// Intensity curve over a burst, like a hand-animated glitch: it eases in with light jitter,
// builds through medium frames to one or two heavy hits near the middle, then settles back.
// level: 0 light, 1 medium, 2 heavy. pos is how far into the burst we are (0..255).
static int curve_level(int pos, int peak) {
    if (pos < 50 || pos > 215) return 0;
    if (pos > 95 && pos < 175) return chance(peak) ? 2 : 1;
    return chance(70) ? 1 : 0;
}

// Transition frame (his last two frames): every row turns into smeared horizontal streaks,
// taken from the old or new image. mix (0..255) is how much of the new image shows through;
// smear is how far the streaks stretch.
static void streak_frame(uint8_t *buf, const uint8_t *from, const uint8_t *to, int mix, int smear) {
    for (int x = 0; x < COLS;) {
        int            h   = rnd_range(1, 4);
        const uint8_t *src = (int)(rnd() % 256) < mix ? to : from;
        int            d   = chance(40) ? rnd_dir(1, 3 + smear) : 0;
        for (int r = x; r < x + h && r < COLS; r++) {
            uint32_t v = shifted(get_col(src, r), d);
            for (int k = 0; k < smear; k++) v |= chance(50) ? v << 1 : v >> 1;
            if (smear > 1 && chance(60)) v &= rnd() | rnd(); // break the streaks into dashes
            set_col(buf, r, v);
        }
        x += h;
    }
    if (smear > 2 && chance(50)) static_noise(buf, rnd_range(3, 10));
}

static void make_frame(uint8_t *buf, const uint8_t *logo, int level) {
    if (level >= 2) {
        frame_heavy(buf, logo);
    } else if (level == 1) {
        frame_medium(buf, logo);
    } else {
        frame_light(buf, logo);
    }
}

static bool           soft       = false; // layer-change burst: light/medium frames only, no heavy hits
static const uint8_t *trans_from = 0;     // set while a transition is running

static enum { CLEAN, BURST } state = CLEAN;
static uint32_t next_event = 0;
static uint32_t burst_start = 0;
static uint32_t burst_end   = 0;
static bool     started     = false;

void glitch_seed(uint32_t seed) {
    rng_state = seed ? seed : 0x9e3779b9;
}

void glitch_burst(uint32_t now, uint16_t ms) {
    started    = true;
    soft        = true;
    state       = BURST;
    burst_start = now;
    burst_end   = now + ms;
    next_event = now;
}

void glitch_transition(uint32_t now, uint16_t ms, const uint8_t *from) {
    glitch_burst(now, ms);
    soft       = false;
    trans_from = from;
}

uint32_t glitch_random(uint32_t lo, uint32_t hi) {
    return lo + rnd() % (hi - lo + 1);
}

bool glitch_active(void) {
    return state == BURST;
}

bool glitch_render(uint8_t *buf, const uint8_t *logo, uint32_t now, bool allow_glitch) {
    if (!started) {
        started    = true;
        next_event = now + 1500;
    }
    if (state == BURST) {
        if ((int32_t)(now - burst_end) >= 0) {
            trans_from = 0;
            state      = CLEAN;
            next_event = now + (uint32_t)rnd_range(GLITCH_MIN_GAP_MS, GLITCH_MAX_GAP_MS);
            memcpy(buf, logo, GLITCH_BUF_SIZE);
            return true;
        }
        if ((int32_t)(now - next_event) >= 0) {
            int pos = (int)((now - burst_start) * 256 / (burst_end - burst_start));
            if (trans_from) {
                // ease in with ordinary glitches on the old image, peak in streaks, ease out on the new one
                int tri = pos < 128 ? pos : 255 - pos; // 0..127..0
                if (pos < 40) {
                    make_frame(buf, trans_from, 1);
                } else if (pos > 215) {
                    make_frame(buf, logo, 0);
                } else {
                    streak_frame(buf, trans_from, logo, pos, 1 + tri / 24);
                }
            } else if (soft) {
                make_frame(buf, logo, pos > 40 && pos < 200 && chance(40) ? 1 : 0);
            } else {
                make_frame(buf, logo, curve_level(pos, 65));
            }
            next_event = now + GLITCH_FRAME_MS;
            return true;
        }
        return false;
    }
    // CLEAN
    if (allow_glitch && (int32_t)(now - next_event) >= 0) {
        soft        = false;
        state       = BURST;
        burst_start = now;
        burst_end   = now + (uint32_t)rnd_range(GLITCH_MIN_BURST_MS, GLITCH_MAX_BURST_MS);
        next_event = now;
        return glitch_render(buf, logo, now, allow_glitch);
    }
    if (!allow_glitch) next_event = now + 1500; // first glitch comes soon after you start typing again
    return false;
}
