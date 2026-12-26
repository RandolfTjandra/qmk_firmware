// aquarium: a little fish tank. Four fish cruise about and turn with a squash (the sprite
// narrows to edge-on and widens the other way) instead of an instant mirror; a bubbler
// puffs bubbles, two weeds sway, pebbles at the bottom. Each keypress drops a food flake
// from the surface and the nearest fish race to eat it. Integer maths only (Q8 positions).

#define SURF 6      // water surface row
#define FLOOR 116   // first gravel row (flakes settle on FLOOR-1)

// ---- fish sprites, facing right. '#' lit outline, 'o' blank body, 'e' eye (lit) ----
typedef struct { int w, h; const char *rows[11]; } spr_t;
static const spr_t SPR[4] = {
    {12, 7, { // classic
        ".....####...",
        "#...#oooo#..",
        "##.#oooooo#.",
        "#o#ooooooeo#",
        "##.#oooooo#.",
        "#...#oooo#..",
        ".....####...",
    }},
    {10, 11, { // angelfish: tall fins
        "....#.....",
        "....##....",
        "....#o#...",
        "...#ooo##.",
        "#.#oooooo#",
        "##ooooooe#",
        "#.#oooooo#",
        "...#ooo##.",
        "....#o#...",
        "....##....",
        "....#.....",
    }},
    {7, 3, { // minnow
        "#..###.",
        "##oooe#",
        "#..###.",
    }},
    {10, 7, { // round puffer
        "....###...",
        "..##ooo##.",
        "#.#oooooe#",
        "##ooooooo#",
        "#.#oooooo#",
        "..##ooo##.",
        "....###...",
    }},
};

// draw sprite centred at (cr, cc) with horizontal scale s: 256 = facing right, -256 = left
static void fish_draw(const spr_t *sp, int cr, int cc, int s) {
    int as = s < 0 ? -s : s;
    int hw = (sp->w * as + 511) / 512; // half width in px
    int r0 = cr - sp->h / 2;
    for (int dx = -hw; dx < hw; dx++) {
        int v = as < 24 ? sp->w : (dx * 2 + 1) * 256 / s + sp->w; // source position in half pixels (pixel centre)
        if (v < 0) continue;
        int src = v / 2;
        if (src >= sp->w) continue;
        for (int r = 0; r < sp->h; r++) {
            char ch = sp->rows[r][src];
            if (ch == '#' || ch == 'e') px(r0 + r, cc + dx);
            else if (ch == 'o') unpx(r0 + r, cc + dx);
            if (ch == 'e' && as < 160) unpx(r0 + r, cc + dx); // eye hidden when edge-on
        }
    }
}

typedef struct { int x, y, vx, vy, tx, ty, face, turn, wait, sp, max, react, gulp, chasing; } fish_t;
typedef struct { int x, y, age, seed; bool on; } flake_t;
typedef struct { int x, y, age, seed; bool on; } bub_t;
#define NF 4
#define NFL 5
#define NB 8
static fish_t fish[NF];
static flake_t fl[NFL];
static bub_t bub[NB];
static int splash_c = -1, splash_f = 99;
static bool inited = false;
static uint32_t frozen[H];
static bool have_frozen = false;
static uint32_t rng = 12345;
static uint32_t rnd(void) { rng = hash(rng + 0x9e37); return rng; }

static int ilen(int a, int b) { a = abs(a), b = abs(b); return a > b ? a + b * 3 / 8 : b + a * 3 / 8; } // ~length, no sqrt

static void new_target(fish_t *f) {
    const spr_t *sp = &SPR[f->sp];
    int mx = sp->w / 2 + 1, my = sp->h / 2 + 1;
    f->tx = (mx + (int)(rnd() % (unsigned)(W - 2 * mx))) << 8;
    int lo = SURF + 6 + my, hi = FLOOR - 24 - my;               // wander rows
    int ty = (f->y >> 8) - 30 + (int)(rnd() % 61);               // somewhere nearby, up or down
    if (ty < lo) ty = lo + (int)(rnd() % 10);
    if (ty > hi) ty = hi - (int)(rnd() % 10);
    f->ty = ty << 8;
    f->wait = 80 + rnd() % 120;
}

static void init(void) {
    static const int start[NF][3] = {{0, 9, 30}, {1, 20, 62}, {2, 12, 90}, {3, 21, 100}}; // sprite, col, row
    static const int maxs[NF] = {110, 85, 140, 75};  // cruise speed (Q8 px/frame)
    for (int i = 0; i < NF; i++) {
        fish_t *f = &fish[i];
        memset(f, 0, sizeof *f);
        f->sp = start[i][0], f->x = start[i][1] << 8, f->y = start[i][2] << 8;
        f->face = i & 1 ? -1 : 1, f->turn = -1, f->max = maxs[i];
        f->react = 2 + i * 3;
        new_target(f);
    }
    inited = true;
}

// ---- static bits ----
static void gravel(void) {
    for (int c = 0; c < W; c++) { // lumpy top
        int top = FLOOR + (hash(c * 7 + 1) % 3 == 0) - (hash(c / 3 + 50) % 4 == 0);
        px(top, c);
    }
    for (int k = 0; k < 3; k++) { // rows of little round pebbles, offset like brickwork
        int r = FLOOR + 3 + k * 4;
        for (int c = (k & 1) ? 1 : -2; c < W; c += 5) {
            px(r - 1, c + 1), px(r - 1, c + 2);
            px(r, c), px(r, c + 3);
            px(r + 1, c + 1), px(r + 1, c + 2);
        }
    }
}

// weed: a clump of thin strands that fan out and sway, more towards the tips
static void strand(int base_c, int len, int spread, int phase, int amp) {
    int pc = base_c, pr = FLOOR - 1;
    for (int h = 0; h <= len; h++) {
        int r = FLOOR - 1 - h;
        int off = (amp * h * h / (len * len)) * isin(phase - h * 10) / 256 + spread * 16 * h / len; // Q4
        int c = base_c + (off + (off < 0 ? -8 : 8)) / 16;
        if (h) line(pr, pc, r, c); else px(r, c);
        pr = r, pc = c;
    }
}
static void weed(int base_c, int len, int phase, int amp) {
    strand(base_c - 2, len * 3 / 4, -3, phase + 200, amp * 3 / 4);
    strand(base_c + 2, len * 2 / 3, 3, phase + 420, amp * 2 / 3);
    strand(base_c, len, 0, phase, amp);
}

static void scene(const in_t *in) {
    if (in->rest && have_frozen) { memcpy(cv, frozen, sizeof cv); return; } // still tank
    if (!inited || in->t == 0) init();
    uint32_t f = in->t / 50;

    // ---- food: one flake per keypress (a few in the water at most) ----
    static int since_flake = 99;
    since_flake++;
    if (in->key && since_flake >= 6) { // at most ~3 flakes a second
        since_flake = 0;
        for (int i = 0; i < NFL; i++)
            if (!fl[i].on) {
                fl[i].on = true, fl[i].age = 0, fl[i].seed = rnd() & 1023;
                fl[i].x = (5 + (int)(rnd() % 22)) << 8, fl[i].y = (SURF + 1) << 8;
                splash_c = fl[i].x >> 8, splash_f = 0;
                break;
            }
    }
    for (int i = 0; i < NFL; i++) {
        flake_t *p = &fl[i];
        if (!p->on) continue;
        p->age++;
        if (p->y < (FLOOR - 1) << 8) p->y += 110; // sinks ~8 px a second
        else if (p->age > 300) p->on = false;   // lies on the gravel a while
    }

    weed(7, 44, (int)f * 9, 48); // back weed, behind the fish

    // ---- fish ----
    for (int i = 0; i < NF; i++) {
        fish_t *q = &fish[i];
        const spr_t *sp = &SPR[q->sp];
        // nearest flake
        int best = -1, bd = 1 << 30;
        for (int k = 0; k < NFL; k++)
            if (fl[k].on && fl[k].age > q->react) {
                int d = ilen(fl[k].x - q->x, fl[k].y - q->y);
                if (d < bd) bd = d, best = k;
            }
        int tx, ty, vmax;
        if (best < 0 && q->chasing) new_target(q), q->wait = 20 + rnd() % 40; // food gone: wander off
        q->chasing = best >= 0;
        if (best >= 0) {
            int mouth = (sp->w / 2) << 8;
            tx = fl[best].x - q->face * mouth, ty = fl[best].y;
            vmax = q->max * 3 + 120; // dash
            if (abs(fl[best].x - q->x) < mouth + (2 << 8) && abs(fl[best].y - q->y) < ((sp->h / 2 + 2) << 8)) fl[best].on = false, q->gulp = 6; // reached it: eaten
        } else {
            if (--q->wait <= 0 || ilen(q->tx - q->x, q->ty - q->y) < 2 << 8) new_target(q);
            tx = q->tx, ty = q->ty, vmax = q->max;
        }
        int dx = tx - q->x, dy = ty - q->y, d = ilen(dx, dy);
        int want_vx = 0, want_vy = 0;
        if (d > 64) {
            int sp_ = d < (8 << 8) ? vmax * d / (8 << 8) + 10 : vmax; // ease in on arrival
            want_vx = dx * sp_ / d, want_vy = dy * sp_ / d * 3 / 4;   // fish prefer swimming level
        }
        q->vx += (want_vx - q->vx) / 10, q->vy += (want_vy - q->vy) / 10;
        q->x += q->vx, q->y += q->vy;
        int minr = (SURF + 3 + sp->h / 2) << 8, maxr = (FLOOR - 2 - sp->h / 2) << 8;
        int minc = (sp->w / 2) << 8, maxc = (W - sp->w / 2) << 8;
        if (q->y < minr) q->y = minr;
        if (q->y > maxr) q->y = maxr;
        if (q->x < minc) q->x = minc;
        if (q->x > maxc) q->x = maxc;
        // turning: squash through edge-on over 8 frames
        if (q->turn < 0 && ((q->vx > 18 && q->face < 0) || (q->vx < -18 && q->face > 0))) q->turn = 0;
        int s = q->face * 256;
        if (q->turn >= 0) {
            s = q->face * icos(q->turn * 512 / 8);
            if (++q->turn > 8) q->turn = -1, q->face = -q->face, s = q->face * 256;
        }
        if (q->gulp > 0) q->gulp--;
        fish_draw(sp, q->y >> 8, q->x >> 8, s);
    }

    // ---- front weed, over the fish ----
    weed(19, 20, (int)f * 11 + 300, 30);

    // ---- bubbler and bubbles ----
    {
        int bc = 26;
        cv[FLOOR - 2] |= sh(0x7u, bc - 1), cv[FLOOR - 1] |= sh(0x1fu, bc - 2); // stone
        int every = in->wpm > 30 ? 5 : 12;
        if (f % (uint32_t)every == 0)
            for (int i = 0; i < NB; i++)
                if (!bub[i].on) { bub[i].on = true, bub[i].x = bc << 8, bub[i].y = (FLOOR - 3) << 8, bub[i].age = 0, bub[i].seed = rnd() & 1023; break; }
        for (int i = 0; i < NB; i++) {
            bub_t *b = &bub[i];
            if (!b->on) continue;
            b->age++;
            b->y -= 90 + b->age * 2;
            int r = b->y >> 8, c = bc + isin(b->seed + b->age * 24) * 3 / 256 / 2;
            if (r <= SURF + 1) { b->on = false; continue; }
            int size = b->age < 10 ? 1 : b->age < 30 ? 2 : 3;
            if (size == 1) px(r, c);
            else if (size == 2) px(r, c), px(r, c + 1), px(r + 1, c), px(r + 1, c + 1);
            else px(r - 1, c), px(r + 1, c), px(r, c - 1), px(r, c + 1);
        }
    }

    // ---- flakes ----
    for (int i = 0; i < NFL; i++)
        if (fl[i].on) {
            int r = fl[i].y >> 8, c = (fl[i].x >> 8) + (r < FLOOR - 1 ? isin(fl[i].seed + fl[i].age * 20) / 200 : 0);
            px(r, c), px(r, c + 1);
        }

    // ---- surface, with a little splash where a flake lands ----
    cv[SURF] = ~0u;
    if (splash_f < 6) {
        int k = splash_f / 2 + 1;
        unpx(SURF, splash_c), unpx(SURF, splash_c + 1);
        px(SURF - 1 - (splash_f < 3), splash_c - k), px(SURF - 1 - (splash_f < 3), splash_c + 1 + k);
        splash_f++;
    }
    gravel();

    memcpy(frozen, cv, sizeof cv), have_frozen = true;
}
