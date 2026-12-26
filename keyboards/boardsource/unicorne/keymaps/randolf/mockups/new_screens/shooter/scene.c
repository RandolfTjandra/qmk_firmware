// shooter: typing plays out a little fixed-shooter game.
// A 4x4 formation of original bug sprites sways at the top; a ship at the bottom eases under a
// target and fires one shot per keypress. Bugs peel off in looping dives; clearing the wave
// flashes "WAVE n" and a fresh formation swoops in. Idle: calms to a centred, still pose.
// All positions are fixed point in 1/16 px. Integer maths only.

#define NCOL 4
#define NROW 4
#define NA (NCOL * NROW)
#define COLSP 7      // column pitch (sprites are 5 wide)
#define ROWSP 8      // row pitch (sprites are 5 tall)
#define FTOP 11      // top row of the formation
#define SHIP_Y 120   // ship top row (ship is 7x6)
#define SHOT_Y 117
#define SHOT_V 5     // px per frame
#define NSHOT 6
#define NBURST 6

// ---- sprites: 5x5, '#' lit. [kind][flap frame]
static const char *const SPR[4][2][5] = {
    { // 0: boss (top row, takes two hits)
      {".###.", "#.#.#", "#####", "#.#.#", "#...#"},
      {".###.", "#.#.#", "#####", ".#.#.", ".#.#."} },
    { // 1: moth
      {"#...#", "##.##", ".###.", "##.##", "#...#"},
      {".....", "#.#.#", ".###.", "#.#.#", "....."} },
    { // 2: bee
      {".#.#.", "#.#.#", "#####", "..#..", ".#.#."},
      {".#.#.", "..#..", "#####", "#.#.#", ".#.#."} },
    { // 3: boss, damaged (hollow)
      {".###.", "#...#", "#.#.#", "#...#", "#...#"},
      {".###.", "#...#", "#.#.#", "#...#", ".#.#."} },
};
static const char *const SHIP[6] = {"...#...", "...#...", "..###..", ".#####.", "##.#.##", "#..#..#"};

static void blit(int r, int c, const char *const *rows, int h) {
    for (int i = 0; i < h; i++)
        for (int j = 0; rows[i][j]; j++)
            if (rows[i][j] == '#') px(r + i, c + j);
}

// ---- 3x5 digits and a few letters
static const uint16_t DIG[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
static void glyph3(int r, int c, uint16_t g) { for (int i = 0; i < 15; i++) if (g >> (14 - i) & 1) px(r + i / 3, c + i % 3); }
static void number(int r, int c, uint32_t v, int digits) {
    for (int k = digits - 1; k >= 0; k--, v /= 10) glyph3(r, c + k * 4, DIG[v % 10]);
}
static const char *const LW[5] = {"#...#", "#...#", "#.#.#", "#.#.#", ".#.#."};
static const char *const LA[5] = {".#.", "#.#", "###", "#.#", "#.#"};
static const char *const LV[5] = {"#.#", "#.#", "#.#", "#.#", ".#."};
static const char *const LE[5] = {"###", "#..", "##.", "#..", "###"};

// ---- state
typedef struct { uint8_t st, hp, dir; int16_t s, sx, sy, tx, ex; } alien_t;
enum { A_DEAD, A_FORM, A_DIVE, A_ENTER };
typedef struct { int8_t live; int16_t x, y; } shot_t;
typedef struct { int8_t age; int16_t r, c; } burst_t;

static bool     inited;
static uint32_t fr;               // game frame (frozen at rest)
static int      phase, amp;       // formation sway phase (0..1023) and amplitude (0..256)
static int      flapc;            // wing flap counter
static alien_t  al[NA];
static shot_t   sh_[NSHOT];
static burst_t  bu[NBURST];
static int      ship_x, ship_v;   // ship left edge, 1/16 px
static int      ammo, cool, wait_f, target = -1, tcol = -1;
static uint32_t score, shown;
static int      wave = 1, flash;  // flash > 0: "WAVE n" banner frames left
static int      dive_cd = 40;
static int      star_y[12];
static uint32_t rng = 12345;
static uint32_t rnd(void) { rng = hash(rng + 0x9e37); return rng; }

static int home_x(int i, int ahead) { // 1/16 px, left edge of slot (includes sway)
    int off = isin(phase + ahead * 8) * 3 * amp / 4096; // amp 256 -> +/-3 px (in 1/16 units: *48/256/256*... )
    return (3 + (i % NCOL) * COLSP) * 16 + off;
}
static int home_y(int i) { return (FTOP + (i / NCOL) * ROWSP) * 16; }

// dive timeline (frames)
#define D1 10 // loop out
#define D2 28 // swoop down past the ship
#define D3 16 // drop back in from the top
// entry timeline
#define EL 26

static void bez(int t, int x0, int y0, int x1, int y1, int x2, int y2, int *x, int *y) { // t 0..256
    int u = 256 - t;
    *x = (u * u * x0 + 2 * u * t * x1 + t * t * x2) >> 16;
    *y = (u * u * y0 + 2 * u * t * y1 + t * t * y2) >> 16;
}

// position of alien i, `ahead` frames into the future (for aiming); 1/16 px of its top-left
static void apos(int i, int ahead, int *x, int *y) {
    alien_t *a = &al[i];
    int s = a->s + ahead;
    if (a->st == A_ENTER) {
        if (s < 0) { *x = -999 * 16; *y = -999 * 16; return; }
        if (s > EL) s = EL;
        int p = s * 256 / EL; p = p * (512 - p) / 256; // fast in, gentle settle
        bez(p, a->sx, a->sy, a->ex, 122 * 16, home_x(i, ahead), home_y(i), x, y);
        return;
    }
    if (a->st != A_DIVE) { *x = home_x(i, ahead); *y = home_y(i); return; }
    int d = a->dir ? 1 : -1, R = 5 * 16;
    if (s < D1) { // half loop up and outwards
        int t = s * 512 / D1;
        *x = a->sx + d * R - d * R * icos(t) / 256;
        *y = a->sy - R * isin(t) / 256;
    } else if (s < D1 + D2) { // accelerate down, weaving toward where the ship was
        int p = (s - D1) * 256 / D2, x1 = a->sx + 2 * d * R;
        *y = a->sy + (140 * 16 - a->sy) * (p * (p + 256) / 2) / 65536;
        *x = x1 + (a->tx - x1) * p / 256 - d * 7 * isin(p * 3 / 2) * 16 / 256;
    } else { // come back in from the top
        if (s > D1 + D2 + D3) s = D1 + D2 + D3;
        int p = ease((s - D1 - D2) * 256 / D3);
        int hx = home_x(i, ahead);
        *x = hx; *y = -8 * 16 + (home_y(i) + 8 * 16) * p / 256;
    }
    if (*x < 0) *x = 0;
    if (*x > 27 * 16) *x = 27 * 16;
}

static void new_wave(bool fly_in, bool refill) { // refill: only empty slots fly in
    // two streams (left half from the left, right half from the right) fly in side by side,
    // each filling its slots top row first (paths arrive from below, so nobody crosses a seated bug)
    static const uint8_t order[NA / 2] = {0, 1, 4, 5, 8, 9, 12, 13};
    for (int k = 0; k < NA; k++) {
        int left = k % 2 == 0, i = order[k / 2];
        if (!left) i = (i / NCOL) * NCOL + (NCOL - 1 - i % NCOL); // mirror slot
        alien_t *a = &al[i];
        if (refill && a->st != A_DEAD) continue;
        a->hp = i < NCOL ? 2 : 1;
        a->st = fly_in ? A_ENTER : A_FORM;
        a->s = -(k / 2) * 6;
        a->sx = (left ? -6 : 33) * 16; a->sy = 40 * 16;
        a->ex = (left ? 9 : 18) * 16;
    }
    target = -1; tcol = -1;
}

static void boom(int r, int c) {
    for (int k = 0; k < NBURST; k++) if (bu[k].age <= 0) { bu[k] = (burst_t){1, (int16_t)r, (int16_t)c}; return; }
}

static int alive(void) { int n = 0; for (int i = 0; i < NA; i++) n += al[i].st != A_DEAD; return n; }

// lowest bug in column c that the shots already flying up that column won't take care of
static int column_pick(int c) {
    int x0 = (home_x(c, 0) + 8) >> 4, pending = 0;
    for (int k = 0; k < NSHOT; k++) pending += sh_[k].live && sh_[k].x >= x0 && sh_[k].x < x0 + 5;
    for (int r = NROW - 1; r >= 0; r--) {
        alien_t *a = &al[r * NCOL + c];
        if (a->st != A_FORM) continue;
        if (pending < a->hp) return r * NCOL + c;
        pending -= a->hp;
    }
    return -1;
}

static bool diver_in_reach(int i) { return al[i].st == A_DIVE && al[i].s >= D1 - 2 && al[i].s < D1 + D2 - 10; }

static void pick_target(void) {
    // a diver swooping down takes priority; otherwise work through one column at a time
    if (target >= 0 && diver_in_reach(target)) return;
    for (int i = 0; i < NA; i++) if (diver_in_reach(i)) { target = i; return; }
    if (tcol >= 0 && (target = column_pick(tcol)) >= 0) return;
    int cand[NCOL], n = 0;
    for (int c = 0; c < NCOL; c++) if (column_pick(c) >= 0) cand[n++] = c;
    if (!n) { target = -1; return; }
    // prefer a neighbouring column so the ship glides rather than zig-zags
    int best = cand[rnd() % n];
    if (tcol >= 0) for (int k = 0; k < n; k++) if (abs(cand[k] - tcol) == 1 && (rnd() & 1)) best = cand[k];
    tcol = best; target = column_pick(tcol);
}

static void settle(void) { // tidy everything up instantly (only used if rest lands mid-action)
    if (flash || !alive()) { flash = 0; new_wave(false, false); }
    for (int i = 0; i < NA; i++) if (al[i].st == A_DIVE || al[i].st == A_ENTER) al[i].st = A_FORM;
    for (int k = 0; k < NSHOT; k++) sh_[k].live = 0;
    for (int k = 0; k < NBURST; k++) bu[k].age = 0;
    amp = 0; flapc = 0;
}

static void step(const in_t *in) {
    fr++;
    bool calm = in->idle > 1500;
    bool fast = in->idle > 900; // wrap up dives/entries quickly once typing pauses
    // sway amplitude eases in/out; flap stops once still
    amp += calm ? (amp > 0 ? -6 : 0) : (amp < 256 ? 8 : 0);
    if (amp < 0) amp = 0;
    if (amp > 256) amp = 256;
    if (amp) phase = (phase + 8) & 1023;
    if (amp) flapc++; else flapc = 0;
    // stars
    int sp = 2 + in->wpm / 12; if (calm) sp = 1;
    for (int k = 0; k < 12; k++) { star_y[k] += sp; if (star_y[k] >= 128 * 16) star_y[k] -= 128 * 16; }

    // banner and wave flow
    if (flash) { if (--flash == 0) { wave++; new_wave(true, false); } }
    else if (!alive()) flash = 24;
    else if (in->idle > 1100 && alive() < NA / 2) { // paused with a thin formation: reinforcements fill in
        bool busy = false;
        for (int i = 0; i < NA; i++) busy |= al[i].st == A_DIVE || al[i].st == A_ENTER;
        if (!busy) new_wave(true, true);
    }

    // aliens advance
    for (int i = 0; i < NA; i++) {
        alien_t *a = &al[i];
        if (a->st == A_ENTER) { a->s += fast ? 2 : 1; if (a->s >= EL) a->st = A_FORM; }
        else if (a->st == A_DIVE) { a->s += fast ? 2 : 1; if (a->s >= D1 + D2 + D3) a->st = A_FORM; }
    }
    // launch a dive now and then while typing
    if (!flash && in->idle < 600 && --dive_cd <= 0) {
        dive_cd = 36 + rnd() % 40;
        int cand[NA], n = 0, divers = 0;
        for (int i = 0; i < NA; i++) { if (al[i].st == A_FORM && i != target) cand[n++] = i; divers += al[i].st == A_DIVE; }
        if (n >= 2 && divers < 2) {
            int i = cand[rnd() % n];
            alien_t *a = &al[i];
            a->st = A_DIVE; a->s = 0; a->sx = home_x(i, 0); a->sy = home_y(i);
            a->dir = (i % NCOL) >= 2; // outer loop away from centre
            a->tx = ship_x + 1 * 16;
        }
    }

    // ship: critically-damped spring toward the aim point
    pick_target();
    int aim = 12 * 16 + 8; // centred
    if (!calm && target >= 0) {
        int ax, ay; apos(target, 0, &ax, &ay);
        int ahead = (SHOT_Y * 16 - ay) / (SHOT_V * 16) + 2; if (ahead < 0) ahead = 0;
        apos(target, ahead, &ax, &ay);
        aim = ax + 2 * 16 - 3 * 16; // alien centre (left+2) under ship centre (left+3)
    }
    if (aim < 0) aim = 0;
    if (aim > 25 * 16) aim = 25 * 16;
    ship_v += (aim - ship_x) / 7 - ship_v * 9 / 16;
    ship_x += ship_v;

    // firing
    if (in->nkeys) ammo += in->nkeys;
    if (ammo > 4) ammo = 4;
    bool entering = false; for (int i = 0; i < NA; i++) entering |= al[i].st == A_ENTER;
    if (calm || target < 0 || entering) ammo = 0; // nothing to shoot at (banner, fly-in): hold fire
    if (cool) cool--;
    if (ammo) wait_f++;
    int dx = aim - ship_x; if (dx < 0) dx = -dx;
    if (ammo && !cool && (dx < 20 || wait_f > 4)) {
        for (int k = 0; k < NSHOT; k++) if (!sh_[k].live) {
            sh_[k] = (shot_t){1, (int16_t)((ship_x + 8) / 16 + 3), SHOT_Y};
            ammo--; cool = 2; wait_f = 0; break;
        }
    }
    // shots move + hit test along their path
    for (int k = 0; k < NSHOT; k++) {
        shot_t *s = &sh_[k];
        if (!s->live) continue;
        for (int m = 0; m < SHOT_V && s->live; m++) {
            s->y--;
            if (s->y < -3) { s->live = 0; break; }
            for (int i = 0; i < NA; i++) {
                alien_t *a = &al[i];
                if (a->st == A_DEAD || a->st == A_ENTER) continue;
                int ax, ay; apos(i, 0, &ax, &ay); ax = (ax + 8) >> 4; ay = (ay + 8) >> 4;
                if (s->x >= ax && s->x < ax + 5 && s->y >= ay && s->y < ay + 5) {
                    s->live = 0;
                    if (--a->hp == 0) {
                        boom(ay + 2, ax + 2);
                        score += a->st == A_DIVE ? (i < NCOL ? 150 : 80) : (i < NCOL ? 50 : i < 2 * NCOL ? 30 : 20);
                        a->st = A_DEAD;
                        if (i == target) target = -1;
                    } else boom(ay + 2, ax + 2); // first boss hit: a spark, the bug turns hollow
                    break;
                }
            }
        }
    }
    for (int k = 0; k < NBURST; k++) if (bu[k].age > 0 && ++bu[k].age > 7) bu[k].age = 0;
    if (shown < score) shown += score - shown < 10 ? score - shown : 10; // score ticks up
}

static void draw_burst(const burst_t *b) {
    int st = (b->age - 1) / 2; // 0..4
    int r = b->r, c = b->c;
    static const int8_t d8[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    if (st == 0) { px(r, c); for (int k = 0; k < 4; k++) px(r + d8[k][0], c + d8[k][1]); return; }
    int ro = st + 1, rd = st; // orth/diag reach
    for (int k = 0; k < 8; k++) {
        int d = k < 4 ? ro : rd;
        if (st == 3 && k < 4) continue; // last puff: diagonal sparks only
        px(r + d8[k][0] * d, c + d8[k][1] * d);
        if (st == 1 && k < 4) px(r + d8[k][0] * (d - 1), c + d8[k][1] * (d - 1));
    }
}

static void scene(const in_t *in) {
    if (!inited) {
        inited = true;
        new_wave(false, false);
        ship_x = 12 * 16 + 8;
        for (int k = 0; k < 12; k++) star_y[k] = (hash(k * 7 + 3) % 128) * 16;
    }
    static bool was_rest;
    if (in->rest) { if (!was_rest) settle(); }
    else step(in);
    was_rest = in->rest;

    // stars (sparse, one pixel, skip the score strip)
    for (int k = 0; k < 8; k++) { int r = star_y[k] >> 4; if (r > 7) px(r, hash(k * 13 + 1) % 32); }
    for (int r = 116; r < 128; r++) cv[r] = 0; // keep the ship's lane clean of stars
    // score
    number(1, 6, shown, 5);
    // formation + divers
    int fl = (flapc / 6) & 1;
    for (int i = 0; i < NA; i++) {
        alien_t *a = &al[i];
        if (a->st == A_DEAD || (a->st == A_ENTER && a->s < 0)) continue;
        int x, y; apos(i, 0, &x, &y);
        int kind = i < NCOL ? (a->hp == 1 ? 3 : 0) : i < 2 * NCOL ? 1 : 2;
        int f = a->st == A_FORM ? fl : (fr / 3) & 1; // flyers flap faster
        blit((y + 8) >> 4, (x + 8) >> 4, SPR[kind][f], 5);
    }
    // bursts, shots, ship
    for (int k = 0; k < NBURST; k++) if (bu[k].age > 0) draw_burst(&bu[k]);
    for (int k = 0; k < NSHOT; k++) if (sh_[k].live) for (int j = 0; j < 3; j++) px(sh_[k].y + j, sh_[k].x);
    int sx = (ship_x + 8) >> 4;
    blit(SHIP_Y, sx, SHIP, 6);
    // banner
    if (flash && (flash > 18 || (flash / 3) & 1)) {
        int r = 58, c = 4;
        for (int k = 0; k < 7; k++) cv[r - 1 + k] &= ~(((1u << 26) - 1) << 3); // clear behind the text
        blit(r, c, LW, 5); blit(r, c + 6, LA, 5); blit(r, c + 10, LV, 5); blit(r, c + 14, LE, 5);
        number(r, c + 20, (wave + 1) % 100, wave + 1 >= 10 ? 2 : 1);
    }
}
