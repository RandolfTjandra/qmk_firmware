// bounce: the ランドルフ logo as a small vertical tile, bouncing round the screen like the old
// DVD screensaver. Every wall hit flips it between outline and solid; now and then it lands
// exactly in a corner and the screen celebrates. Typing nudges it faster. Integer maths only.

// ---- the tile: 5 small kana (7x7, hand-drawn after logo[]) stacked vertically in a frame ----
#define TW 11
#define TH 51
#define XM (W - TW) // 21: horizontal travel
#define YM (H - TH) // 77: vertical travel
static const char *KANA[5][7] = {
    {".#####.", ".......", "#######", "......#", ".....#.", "...##..", ".##...."},  // ラ
    {"##.....", "..#...#", ".....#.", "....#..", "...#...", ".##....", "#......"},  // ン
    {".#..#.#", ".#..#.#", ".##....", ".#.##..", ".#...#.", ".#.....", ".#....."},  // ド
    {".#..#..", ".#..#..", ".#..#..", ".#..#..", ".#..#.#", "#...##.", "#...#.."},  // ル
    {"#######", "......#", "......#", ".....#.", "....#..", "..##...", "##....."}}; // フ
static uint16_t tile[TH]; // bit c = column c of the tile (frame + kana)
static uint16_t tmask[TH]; // the tile's rounded silhouette

static void build_tile(void) {
    for (int r = 0; r < TH; r++) {
        bool edge = r == 0 || r == TH - 1;
        tmask[r] = (uint16_t)((1u << TW) - 1);
        if (edge) tmask[r] &= (uint16_t)~(1u | 1u << (TW - 1)); // rounded corners
        tile[r] = edge ? tmask[r] : (uint16_t)(1u | 1u << (TW - 1));
    }
    for (int k = 0; k < 5; k++)
        for (int y = 0; y < 7; y++)
            for (int x = 0; x < 7; x++)
                if (KANA[k][y][x] == '#') tile[2 + k * 10 + y] |= (uint16_t)(1u << (2 + x));
}

// ---- 3x5 font for CORNER! ----
static const uint8_t F_C[5] = {7, 4, 4, 4, 7}, F_O[5] = {7, 5, 5, 5, 7}, F_R[5] = {6, 5, 6, 5, 5},
                     F_N[5] = {6, 5, 5, 5, 5}, F_E[5] = {7, 4, 6, 4, 7}, F_X[5] = {2, 2, 2, 0, 2};
static void glyph(const uint8_t *g, int r, int c) {
    for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if (g[y] >> (2 - x) & 1) px(r + y, c + x);
}

// ---- state ----
#define L_CORNER 231u // path length (in s units) between exact corner hits: lcm of the two wall periods
typedef struct { int16_t r, c, vr, vc; uint8_t life, star; } spark_t;
static spark_t  sp[28];
static uint32_t S, last_t;          // S: distance along the path, 1/256 units
static int      spd, inv, inv_lvl;  // speed (1/256 per frame), tile inverted?, shown inversion 0..16
static int      glow, glow_side, glow_r, glow_c, party, corner_r, corner_c;
static uint32_t seed;

static int tri(uint32_t v, uint32_t m) { v %= 2 * m; return (int)(v > m ? 2 * m - v : v); }
static int posx(uint32_t s) { return tri(s * 2, XM * 256u); } // 1/256 px
static int posy(uint32_t s) { return tri(s * 3, YM * 256u); }

static void spark(int r, int c, int vr, int vc, int life, int star) {
    for (int i = 0; i < (int)(sizeof sp / sizeof sp[0]); i++)
        if (!sp[i].life) { sp[i] = (spark_t){(int16_t)(r * 16), (int16_t)(c * 16), (int16_t)vr, (int16_t)vc, (uint8_t)life, (uint8_t)star}; return; }
}
static int rnd(int n) { seed = hash(seed + 0x9e37); return (int)(seed % (uint32_t)n); }

static void scene(const in_t *in) {
    if (in->t == 0 || in->t < last_t) {
        build_tile();
        memset(sp, 0, sizeof sp);
        // start so the first exact corner arrives about 7 s in (see notes.md)
        S = (L_CORNER - 52) * 256u, spd = 64, inv = 0, inv_lvl = 0, glow = 0, party = 0, seed = 1;
    }
    last_t = in->t;

    if (!in->rest) {
        int target = 64 + in->wpm * 40 / 90; // typing: up to ~1.6x
        spd += (target - spd + (target > spd) - (target < spd)) / 8;
        uint32_t s0 = S, s1 = S + (uint32_t)spd;
        S = s1;
        bool hx = s0 * 2 / (XM * 256u) != s1 * 2 / (XM * 256u);
        bool hy = s0 * 3 / (YM * 256u) != s1 * 3 / (YM * 256u);
        int x = posx(S) >> 8, y = posy(S) >> 8;
        if (hx || hy) {
            inv ^= 1;
            glow = 6, glow_side = hx && hy ? 2 : hx ? 0 : 1;
            glow_r = y, glow_c = x;
            int n = 3;
            if (s0 / (L_CORNER * 256u) != s1 / (L_CORNER * 256u)) { // exact corner!
                party = 60, n = 0;
                corner_r = y ? H - 1 : 0, corner_c = x ? W - 1 : 0;
                int dr = y ? -1 : 1, dc = x ? -1 : 1;
                for (int i = 0; i < 18; i++) spark(corner_r, corner_c, dr * (18 + rnd(56)), dc * (8 + rnd(40)), 16 + rnd(18), 0);
            }
            for (int i = 0; i < n; i++) { // a few chips off the wall
                if (hx) spark(y + 8 + rnd(TH - 16), x ? W - 1 : 0, rnd(17) - 8, (x ? -1 : 1) * (6 + rnd(10)), 6 + rnd(5), 0);
                else spark(y ? H - 1 : 0, x + 2 + rnd(TW - 4), (y ? -1 : 1) * (8 + rnd(10)), rnd(13) - 6, 6 + rnd(5), 0);
            }
        }
        // dither towards the new look over ~3 frames instead of popping
        inv_lvl += inv ? 8 : -8;
        if (inv_lvl < 0) inv_lvl = 0;
        if (inv_lvl > 16) inv_lvl = 16;
        if (party > 30 && party < 58) inv_lvl = ((party / 3) & 1) ^ inv ? 16 : 0; // hard strobe while celebrating
        if (party > 8 && party < 56 && party % 3 == 0) { // twinkling stars pop up around the screen
            int r = 4 + rnd(H - 8), c = 3 + rnd(W - 6);
            spark(r, c, 0, 0, 9, 1);
        }
        for (int i = 0; i < (int)(sizeof sp / sizeof sp[0]); i++)
            if (sp[i].life) {
                sp[i].r += sp[i].vr, sp[i].c += sp[i].vc, sp[i].life--;
                sp[i].vr = (int16_t)(sp[i].vr * 7 / 8), sp[i].vc = (int16_t)(sp[i].vc * 7 / 8);
            }
        if (glow) glow--;
        if (party) party--;
    } else { // at rest: drop all effects and hold the tile still
        memset(sp, 0, sizeof sp);
        glow = party = 0, inv_lvl = inv ? 16 : 0;
    }

    int x = posx(S) >> 8, y = posy(S) >> 8;

    // wall glow where it hit: a dithered bar along the wall that fades out
    if (glow) {
        int lv = glow * 3;
        if (glow_side != 1) { // side wall
            int c = glow_c ? W - 1 : 0;
            for (int r = glow_r - 3; r < glow_r + TH + 3; r++) if (bayer(c, r) < lv) px(r, c);
        }
        if (glow_side != 0) {
            int r = glow_r ? H - 1 : 0;
            for (int c = glow_c - 3; c < glow_c + TW + 3; c++) if (bayer(c, r) < lv) px(r, c);
        }
    }

    // the tile
    for (int r = 0; r < TH; r++) {
        uint32_t m = (uint32_t)tmask[r], t = (uint32_t)tile[r];
        uint32_t fill = dither_mask(y + r, inv_lvl) >> x & m; // solid part grows in by dither
        uint32_t row = (t & ~fill) | (fill & ~t);
        row |= t & ((r == 0 || r == TH - 1) ? m : (1u | 1u << (TW - 1))); // the frame always shows
        cv[y + r] &= ~sh(m, x);
        cv[y + r] |= sh(row, x);
    }

    // sparks
    for (int i = 0; i < (int)(sizeof sp / sizeof sp[0]); i++)
        if (sp[i].life) {
            int r = sp[i].r >> 4, c = sp[i].c >> 4;
            if (sp[i].star) { // 4-point star that grows then shrinks
                int a = sp[i].life > 6 ? 1 : sp[i].life > 3 ? 2 : sp[i].life > 1 ? 1 : 0;
                px(r, c);
                for (int k = 1; k <= a; k++) px(r - k, c), px(r + k, c), px(r, c - k), px(r, c + k);
                continue;
            }
            if (sp[i].life > 3 || (sp[i].life & 1)) px(r, c);
            if (sp[i].life > 12) px(r - 1, c), px(r + 1, c), px(r, c - 1), px(r, c + 1); // fresh ones are + shaped
        }

    // CORNER! banner, on the side away from the corner; blinks in then holds
    if (party && party < 57 && (party > 45 ? (party & 2) : 1)) {
        int br = corner_r ? 30 : 88, bc = 1;
        for (int r = br - 3; r < br + 8; r++) cv[r] = 0;
        for (int c = bc; c < bc + 30; c++) px(br - 3, c), px(br + 7, c);
        for (int r = br - 3; r < br + 8; r++) px(r, bc), px(r, bc + 29);
        const uint8_t *g[7] = {F_C, F_O, F_R, F_N, F_E, F_R, F_X};
        for (int i = 0; i < 7; i++) glyph(g[i], br, bc + 2 + i * 4 - (i == 6));
    }

    if (party > 57) for (int r = 0; r < H; r++) cv[r] = ~cv[r]; // the hit itself: a flash
}
