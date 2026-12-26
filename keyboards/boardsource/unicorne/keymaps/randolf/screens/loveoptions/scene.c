// Plays dance.h (written by dance.py) on the 32 x 128 screen, 20 frames a second. It plays to the end, then again unless the keyboard is at rest.
#include "dance.h"

enum { DANCE_ROWS = 122, DANCE_BANK = 940 };
_Static_assert(sizeof(dance_steps) / sizeof(*dance_steps) == DANCE_FRAMES * DANCE_ROWS, "missing dance rows");

static void scene(const in_t *in) {
    static uint16_t frame;
    static uint32_t hold[H];
    if (!in->t) frame = 0;
    if (in->rest && in->t) {
        memcpy(cv, hold, sizeof hold);
        return;
    }
    if (in->song) { // in time with the music
        int32_t f = in->song_ms < 0 ? 0 : in->song_ms / 50;
        frame     = (uint16_t)(f < DANCE_FRAMES ? f : DANCE_FRAMES - 1);
    }
    bool    empty = in->song && in->song_ms < 0;                       // the song hasn't got to the dance yet: just the stage
    int32_t beat  = empty ? in->song_ms / 50 + 15360 : frame;          // for the lights and the floor (they repeat every 15360)
    const uint16_t *rows = dance_steps + frame * DANCE_ROWS;
    const uint32_t *patterns = dance_pattern + dance_base[frame / DANCE_BANK];
    for (int i = 0; i < DANCE_ROWS && !empty; ++i) cv[i] = patterns[rows[i]];

    // Sparse lights around the soloist and a stippled stage underfoot.
    for (int i = 0; i < 9; ++i) {
        uint32_t h = hash(17 + i);
        int r = 4 + h % 64, c = (h >> 9) % 32;
        if ((beat / 6 + i * 11) % 40 > 3 && !((cv[r-1] | cv[r] | cv[r+1]) & (7u << (c ? c-1 : 0)))) px(r, c);
    }
    for (int r = 122; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            int drift = isin(c * 38 + beat * 5 + r * 19) / 110;
            if (bayer(c, r) < r - 121 + drift) px(r, c);
        }
    }
    memcpy(hold, cv, sizeof hold);
    idle_playing = !in->rest; // once it's going it plays to the end, whether or not anybody's typing
    if (++frame == DANCE_FRAMES) frame = 0, idle_playing = false; // the end: stops here at rest, or starts again
}
