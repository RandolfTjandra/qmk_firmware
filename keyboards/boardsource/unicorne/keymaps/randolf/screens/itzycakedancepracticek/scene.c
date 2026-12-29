// Plays clip.h (written by fan-cam) on a screen up to 32 wide, 20 frames a second. It plays to the end, then again unless the keyboard is at rest.
#include "clip.h"

_Static_assert(sizeof(clip_steps) / sizeof(*clip_steps) == CLIP_FRAMES * CLIP_ROWS, "missing rows");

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
        frame     = (uint16_t)(f < CLIP_FRAMES ? f : CLIP_FRAMES - 1);
    }
    bool    empty = in->song && in->song_ms < 0;                       // the song hasn't got to the first frame yet: just the stage
    int32_t beat  = empty ? in->song_ms / 50 + 15360 : frame;          // for the lights and the floor (they repeat every 15360)
    const uint16_t *rows = clip_steps + frame * CLIP_ROWS;
    const uint32_t *patterns = clip_pattern + clip_base[frame / CLIP_BANK];
    for (int i = 0; i < CLIP_ROWS && !empty; ++i) cv[i] = patterns[rows[i]];

    // Sparse lights around whoever is on it and a stippled stage underfoot.
    for (int i = 0; i < 9; ++i) {
        uint32_t h = hash(17 + i);
        int r = H / 32 + h % (H / 2), c = (h >> 9) % W;
        if ((beat / 6 + i * 11) % 40 > 3 && !((cv[r-1] | cv[r] | cv[r+1]) & (7u << (c ? c-1 : 0)))) px(r, c);
    }
    for (int r = CLIP_ROWS; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            int drift = isin(c * 38 + beat * 5 + r * 19) / 110;
            if (bayer(c, r) < (r - CLIP_ROWS) * 6 / (H - CLIP_ROWS) + 1 + drift) px(r, c);
        }
    }
    memcpy(hold, cv, sizeof hold);
    idle_playing = !in->rest; // once it's going it plays to the end, whether or not anybody's typing
    if (++frame == CLIP_FRAMES) frame = 0, idle_playing = false; // the end: stops here at rest, or starts again
}
