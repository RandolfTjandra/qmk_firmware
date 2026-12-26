// ecg: a heart monitor. The trace runs down the screen (newest beat enters under the readout).
// Typing speed sets the heart rate; stop typing and it slows, then flatlines. Type again and a
// defibrillator jolt (flash + shake + shock spike) restarts it. Integer maths only.

// ---- 3x5 font (bit 2 = left column) ----
static const uint8_t F_DIG[10][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 3, 1, 7}, {5, 5, 7, 1, 1},
    {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};
static const uint8_t F_B[5] = {6, 5, 6, 5, 6}, F_P[5] = {6, 5, 6, 4, 4}, F_M[5] = {5, 7, 7, 5, 5};
static void glyph(const uint8_t *g, int r, int c) {
    for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if (g[y] >> (2 - x) & 1) px(r + y, c + x);
}

// ---- sprites ('#' = lit), drawn centred on (r, c) ----
static const char *HEART_BIG[] = {".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "...###...", "....#....", 0};
static const char *HEART_SMALL[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#...", 0};
static const char *HEART_HOLLOW[] = {".##...##.", "#..#.#..#", "#...#...#", "#.......#", ".#.....#.", "..#...#..", "...#.#...", "....#....", 0};
static const char *BOLT[] = {"....###", "...###.", "..###..", ".######", "....##.", "...##..", "..##...", ".#.....", 0};
static void sprite(const char **s, int r, int c) {
    int h = 0, w = (int)strlen(s[0]);
    while (s[h]) h++;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (s[y][x] == '#') px(r - h / 2 + y, c - w / 2 + x);
}

// ---- layout ----
#define TR0 19        // first trace row (newest sample)
#define TRN (H - TR0) // trace rows
#define BASE 12       // baseline column; positive deflection goes right
#define SPEED 2       // rows scrolled per frame (25 ms of signal per row)

static int8_t  hist[TRN + 4]; // hist[0] = newest
static int     beat_k, period, bpm16, shown_bpm, pulse, flash, shake, shock_k;
static bool    dead, dying;
static uint32_t last_t;

// One heartbeat, one value per 25 ms row. Long = normal rate, short = fast rate (T moves in).
static const int8_t BEAT_LONG[] = {0, 1, 2, 2, 1, 0, 0, 0, -1, -2, 4, 10, 16, 9, 2, -5, -6, -3, 0, 0, 0, 1, 2, 3, 3, 3, 2, 1};
static const int8_t BEAT_SHORT[] = {1, 2, 1, 0, -2, 6, 16, 7, -6, -3, 0, 1, 2, 3, 2, 1};
static const int8_t SHOCK[] = {6, 14, 18, 12, -2, -9, -11, -7, 0, 6, 7, 3, -2, -4, -2, 0, 1, 0};

static int next_sample(void) {
    if (shock_k >= 0) { // defib shock artefact, then a short pause before the first beat
        int v = shock_k < (int)sizeof SHOCK ? SHOCK[shock_k] : 0;
        if (++shock_k >= (int)sizeof SHOCK + 6) shock_k = -1, beat_k = 0, period = 2400 * 16 / bpm16;
        return v;
    }
    if (dead) return 0;
    bool lng = period >= 30;
    const int8_t *b = lng ? BEAT_LONG : BEAT_SHORT;
    int n = lng ? (int)sizeof BEAT_LONG : (int)sizeof BEAT_SHORT, rk = lng ? 12 : 6;
    int v = beat_k < n ? b[beat_k] : 0;
    if (beat_k == rk) pulse = 4, shown_bpm = bpm16 / 16; // R wave: heart thumps, readout updates
    if (++beat_k >= period) {
        beat_k = 0;
        if (dying) dead = true;
        period = 2400 * 16 / bpm16; // rows per beat = 60000 ms / bpm / 25 ms
    }
    return v;
}

static void scene(const in_t *in) {
    if (in->t == 0 || in->t < last_t) { // (re)shown: start flatlined, waiting for a key
        memset(hist, 0, sizeof hist);
        dead = true, dying = false, bpm16 = 70 * 16, shown_bpm = 0, pulse = flash = shake = 0, shock_k = -1, beat_k = 0, period = 34;
    }
    last_t = in->t;

    if (!in->rest) {
        if (dead && in->key && shock_k < 0) { // jolt
            dead = dying = false, flash = 2, shake = 9, shock_k = 0, bpm16 = 72 * 16, pulse = 0;
        }
        if (!dead) {
            int target = in->idle < 900 ? 64 + in->wpm * 9 / 10 : 34; // typing sets the pace; idle sinks it
            if (target > 150) target = 150;
            bpm16 += (target * 16 - bpm16) / (in->idle < 900 ? 12 : 20);
            if (in->idle > 3800 && !dying && shock_k < 0) dying = true; // last beat, then flatline
        }
        for (int s = 0; s < SPEED; s++) {
            memmove(hist + 1, hist, sizeof hist - 1);
            hist[0] = (int8_t)next_sample();
        }
        if (pulse) pulse--;
        if (shake) shake--;
    }

    // readout: heart (or bolt during the jolt) + BPM
    if (shake > 3) sprite(BOLT, 8, 6);
    else if (dead && shock_k < 0) sprite(HEART_HOLLOW, 8, 6);
    else sprite(pulse >= 2 ? HEART_BIG : HEART_SMALL, 8, 6);
    int v = dead && shock_k < 0 ? 0 : shown_bpm, x = 28;
    do glyph(F_DIG[v % 10], 3, x - 3), x -= 4, v /= 10; while (v);
    glyph(F_B, 10, 17), glyph(F_P, 10, 21), glyph(F_M, 10, 25);
    for (int c = 0; c < W; c += 2) px(16, c); // dotted rule under the readout

    // grid ticks down the right edge, fixed like a monitor graticule
    for (int r = TR0 + 3; r < H; r += 8) px(r, 31);

    // trace
    int dx = shake ? ((shake & 1) ? 1 : -1) * (shake + 1) / 3 : 0;
    for (int i = 0; i < TRN - 1; i++) line(TR0 + i, BASE + hist[i] + dx, TR0 + i + 1, BASE + hist[i + 1] + dx);
    // glowing write head at the newest sample
    px(TR0, BASE + hist[0] + dx - 1), px(TR0, BASE + hist[0] + dx + 1);

    if (flash) { // defib flash: invert the screen for two frames
        for (int r = 0; r < H; r++) cv[r] = ~cv[r];
        if (!in->rest) flash--;
    }
}
