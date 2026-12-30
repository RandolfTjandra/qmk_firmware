// Plays clip.h (written by fan-cam) on a screen of any width, 20 frames a second. It plays to the end, then again unless the keyboard is at rest.
// Whole numbers only. The keymap's kit.h needs W, H, cv[H][(W + 7) / 8], px, getpx, hash, isin and bayer.
#include "clip.h"

enum { UNIT = W * 4 < H ? W / 32 : H / 128 > 0 ? H / 128 : 1 }; // the lights and the floor grow with the screen

static void clip_frame(int f) {
    const clip_run_t *p = clip_runs + clip_at[f];
    for (int r = 0; r < CLIP_ROWS; ++r) {
        int n = *p++;
        if (n == CLIP_SAME || n == CLIP_TWO) {
            memcpy(cv[r], cv[r - (n == CLIP_SAME ? 1 : 2)], sizeof cv[r]);
            continue;
        }
        if (n == CLIP_RAW) {
            memcpy(cv[r], p, sizeof cv[r]);
            p += (W + 8 * sizeof *p - 1) / (8 * sizeof *p);
            continue;
        }
        for (; n > 1; n -= 2, p += 2) {
            for (int c = p[0]; c < p[1]; ++c) {
                if (!(c & 7) && c + 8 <= p[1]) cv[r][c >> 3] = 0xff, c += 7;
                else px(r, c);
            }
        }
    }
}

static void scene(const in_t *in) {
    static uint16_t frame;
    static uint8_t  hold[H][(W + 7) / 8];
    if (!in->t) frame = 0;
    if (in->rest && in->t) {
        memcpy(cv, hold, sizeof hold);
        return;
    }
    if (in->song) { // in time with the music
        int32_t f = in->song_ms < 0 ? 0 : in->song_ms / 50;
        frame     = (uint16_t)(f < CLIP_FRAMES ? f : CLIP_FRAMES - 1);
    }
    bool    empty = in->song && in->song_ms < 0;              // the song hasn't got to the first frame yet: nobody there
    if (!empty) clip_frame(frame);

#if defined(CLIP_LIGHTS) || defined(CLIP_FLOOR)
    int32_t beat = empty ? in->song_ms / 50 + 15360 : frame; // for the lights and the floor (they repeat every 15360)
#endif
#ifdef CLIP_LIGHTS // a few blinking lights, never touching anybody
    for (int i = 0; i < 9; ++i) {
        uint32_t h = hash(17 + i);
        int      r = H / 32 + h % (H / 2), c = (h >> 9) % W;
        bool     clear = (beat / 6 + i * 11) % 40 > 3;
        for (int y = -UNIT; y < 2 * UNIT && clear; ++y)
            for (int x = -UNIT; x < 2 * UNIT; ++x) clear &= !getpx(r + y, c + x);
        for (int y = 0; y < UNIT && clear; ++y)
            for (int x = 0; x < UNIT; ++x) px(r + y, c + x);
    }
#endif
#ifdef CLIP_FLOOR // dots underfoot
    for (int r = CLIP_ROWS; r < H; ++r) {
        int y = 122 + (r - CLIP_ROWS) * 6 / (H - CLIP_ROWS);
        for (int c = 0; c < W; ++c) {
            int x = c / UNIT, drift = isin(x * 38 + beat * 5 + y * 19) / 110;
            if (bayer(x, y) < y - 121 + drift) px(r, c);
        }
    }
#endif
    memcpy(hold, cv, sizeof hold);
    idle_playing = !in->rest;
    if (++frame == CLIP_FRAMES) frame = 0, idle_playing = false;
}
