// Ant farm: sand between two glass panes. Each keypress lets the digger ant dig a little further;
// two carrier ants haul the sand up and pile it into a hill. The tunnels follow a hidden plan
// (art.py) that traces ランドルフ, so the name slowly appears as the session goes on.
#include "art.h"

#define SURF 26 // surface row (top of the sand)
#define ENT 12  // entrance column
#define HILL_C 24
#define HILL_L 16 // the pile never spills left of this (keeps the entrance clear)
#define HILL_R 30
#define CELLS_PER_GRAIN 7
#define DIGK 10 // quarter-cells of digging per keypress

static uint16_t dep[DIG_N];
static uint32_t dug[H], vis[H]; // dug cells / dug cells you can see (the name + the entrance shaft)
static int nd, credit, hill_n, hill_h[W];
static uint32_t tt, fr; // frozen clock / frame counter (only advance while awake)

typedef struct {
    int16_t h[3];    // tree indices: head, body, tail (tunnel mode)
    int16_t sc, dir; // surface column and facing (surface mode)
    uint8_t state;   // 0 surface->entrance, 1 down, 2 up (carrying), 3 surface->hill, 4 patrol, 5 dig, 6 roam
    uint8_t phase, grain, acc;
    int16_t goal;
    int pick;        // dug count when the load was picked up
} ant_t;
static ant_t ants[3];
static int delivered;

static int cr(int i) { return dig_cell[i] >> 5; }
static int cc(int i) { return dig_cell[i] & 31; }
// link tunnels between the letters run behind the sand, away from the glass: dug but not shown
static bool shown(int i) { return (dig_kana[i >> 3] >> (i & 7) & 1) || (cc(i) == ENT && cr(i) < SURF + 7); }
static void dig(int i) { dug[cr(i)] |= 1u << cc(i); if (shown(i)) vis[cr(i)] |= 1u << cc(i); }
static int step_toward(int a, int b) { // one step along the tunnel tree from a toward b
    if (a == b) return a;
    int x = b, prev = b;
    while (dep[x] > dep[a]) prev = x, x = dig_par[x];
    return x == a ? prev : dig_par[a];
}
static int cheb(int r0, int c0, int r1, int c1) { int a = abs(r0 - r1), b = abs(c0 - c1); return a > b ? a : b; }
static int find_idx(int r, int c) { int v = r << 5 | c; for (int i = 0; i < nd; i++) if (dig_cell[i] == v) return i; return -1; }
static void ant_move(ant_t *a, int to) {
    if (to == a->h[0]) return;
    a->h[2] = a->h[1], a->h[1] = a->h[0], a->h[0] = to, a->phase++;
}
static int top_row(int c) { return SURF - hill_h[c]; }
static int hill_top(void) { int b = HILL_C; for (int c = HILL_L; c <= HILL_R; c++) if (hill_h[c] > hill_h[b]) b = c; return b; }
static void add_grain(void) {
    int c = HILL_C;
    for (int guard = 0; guard < 32; guard++) {
        int l = c > HILL_L && hill_h[c] >= hill_h[c - 1] + 1, r = c < HILL_R && hill_h[c] >= hill_h[c + 1] + 1;
        if (l && r) c += (hash(hill_n * 7 + guard) & 1) ? 1 : -1;
        else if (l) c--;
        else if (r) c++;
        else break;
    }
    hill_h[c]++, hill_n++;
}

static void init(void) {
    memset(dug, 0, sizeof dug), memset(vis, 0, sizeof vis), memset(hill_h, 0, sizeof hill_h);
    credit = hill_n = delivered = 0, tt = fr = 0;
    for (int i = 1; i < DIG_N; i++) dep[i] = dep[dig_par[i]] + 1;
    nd = 5;
    for (int i = 0; i < nd; i++) dig(i);
    ants[0] = (ant_t){{4, 3, 2}, 0, 1, 5, 0, 0, 0, 0, 0};
    ants[1] = (ant_t){{0, 0, 0}, 9, 1, 0, 0, 0, 0, 0, 0};
    ants[2] = (ant_t){{0, 0, 0}, 22, -1, 4, 1, 0, 0, 8, 0};
}

static int speed(const in_t *in) { return 3 + in->wpm / 22; } // quarter-steps per frame

static void update_ant(ant_t *a, const in_t *in, int k) {
    if (a->state == 5) a->goal = 0;
    a->acc += a->state == 5 ? 8 : speed(in); // the digger hurries back to the face at 2 cells/frame
    while (a->acc >= 4) {
        a->acc -= 4;
        switch (a->state) {
        case 5: // digger: walk to the next cell's neighbour, dig into it when there is credit
            if (nd >= DIG_N) { a->state = 6, a->goal = hash(fr) % DIG_N; break; }
            if (credit < 4) return;
            int hr = cr(a->h[0]), hc = cc(a->h[0]), tr = cr(nd), tc = cc(nd);
            if (abs(hr - tr) <= 1 && abs(hc - tc) <= 1) {
                dig(nd);
                ant_move(a, nd);
                nd++, credit -= 4;
                if (credit < 60 || ++a->goal >= 2) { a->acc = 0; return; } // 2 cells a frame when far behind
                break; // one cell per frame at most
            }
            { // walk over: prefer a dug neighbour that gets closer, else follow the tunnel tree
                int best = -1, bd = cheb(hr, hc, tr, tc);
                if (bd > 3) bd = 0; // far away: take the tunnel tree instead
                for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) {
                    int r = hr + dr, c = hc + dc;
                    if ((dr || dc) && r >= 0 && r < H && c >= 0 && c < W && (dug[r] >> c & 1) && cheb(r, c, tr, tc) < bd) {
                        int j = find_idx(r, c);
                        if (j >= 0) best = j, bd = cheb(r, c, tr, tc);
                    }
                }
                ant_move(a, best >= 0 ? best : step_toward(a->h[0], dig_par[nd]));
            }
            break;
        case 6: // done digging: stroll the finished tunnels
            if (a->h[0] == a->goal) { a->goal = hash(fr * 31 + k) % DIG_N; return; }
            ant_move(a, step_toward(a->h[0], a->goal));
            break;
        case 0: // walk the surface to the entrance, then go in if there is digging to haul
            if (a->sc != ENT) { a->dir = a->sc < ENT ? 1 : -1, a->sc += a->dir, a->phase++; break; }
            if (nd > 10 && nd - delivered >= CELLS_PER_GRAIN) { a->state = 1, a->h[0] = a->h[1] = a->h[2] = 0, a->goal = 28 + hash(fr * 7 + k) % 24; break; }
            a->state = 4, a->goal = 15 + hash(fr * 13 + k) % 14; // nothing to carry yet: wander near the plant
            break;
        case 4:
            if (a->sc == a->goal) { a->state = 0; return; }
            a->dir = a->sc < a->goal ? 1 : -1, a->sc += a->dir, a->phase++;
            break;
        case 1: { // down the digger's tunnel to the hand-off point (the digger passes sand back to it)
            int tgt = ants[0].state == 5 ? ants[0].h[2] : nd - 1;
            if (tgt >= nd) tgt = nd - 1;
            while (dep[tgt] > a->goal) tgt = dig_par[tgt];
            if (a->h[0] == tgt) { a->state = 2, a->grain = 1, a->pick = nd; return; }
            ant_move(a, step_toward(a->h[0], tgt));
            break;
        }
        case 2: // up with a load
            if (a->h[0] == 0) { a->state = 3, a->sc = ENT, a->dir = 1; break; }
            ant_move(a, dig_par[a->h[0]]);
            break;
        case 3: { // over to the hill top and drop it
            int g = hill_top();
            if (a->sc == g) {
                if (a->pick > delivered) delivered = a->pick;
                a->grain = 0, a->state = 0;
                return;
            }
            a->dir = a->sc < g ? 1 : -1, a->sc += a->dir, a->phase++;
            break;
        }
        }
    }
}

static bool in_tunnel(const ant_t *a) { return a->state == 1 || a->state == 2 || a->state == 5 || a->state == 6; }
static void draw_ant(const ant_t *a) {
    if (in_tunnel(a)) {
        int r0 = cr(a->h[0]), c0 = cc(a->h[0]), r1 = cr(a->h[1]), c1 = cc(a->h[1]), r2 = cr(a->h[2]), c2 = cc(a->h[2]);
        if (a->h[0] == 0 && a->h[1] == 0) return; // just stepping in/out of the hole
        if (!shown(a->h[0]) || !shown(a->h[2])) // behind the sand: a small dark gap shows where it is
            for (int k = 0; k < 3; k++) for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
                if (!dr || !dc) unpx(cr(a->h[k]) + dr, cc(a->h[k]) + dc);
        px(r0, c0), px(r1, c1), px(r2, c2);
        int dr = r0 - r2, dc = c0 - c2;
        dr = dr > 0 ? 1 : dr < 0 ? -1 : 0, dc = dc > 0 ? 1 : dc < 0 ? -1 : 0;
        int s = (a->phase & 1) ? 1 : -1;
        px(r1 + dc * s, c1 - dr * s); // legs swap sides as it walks
        if (a->grain) px(r0 + dr, c0 + dc);
    } else {
        int c = a->sc, d = a->dir;
        for (int i = 0; i < 3; i++) px(top_row(c - d * i) - 2, c - d * i);
        if (a->phase & 1) px(top_row(c - d) - 1, c - d);
        else px(top_row(c) - 1, c), px(top_row(c - 2 * d) - 1, c - 2 * d);
        if (a->grain) px(top_row(c) - 3, c); // load held up over the head
        else px(top_row(c + d) - 3, c + d);  // antenna
    }
}

static void draw_plant(void) { // a little sprout with two leaves, swaying a pixel at the top
    int c = 5, s = isin((int)(tt / 5) & 1023);
    int top = s > 128 ? 1 : s < -128 ? -1 : 0;
    for (int i = 1; i <= 5; i++) px(SURF - i, c);
    px(SURF - 6, c + top), px(SURF - 7, c + top);
    px(SURF - 3, c - 1), px(SURF - 4, c - 2), px(SURF - 4, c - 3), px(SURF - 5, c - 3); // left leaf
    px(SURF - 5, c + 1), px(SURF - 6, c + 2), px(SURF - 6, c + 3), px(SURF - 7, c + 3); // right leaf
    px(SURF - 8, c + top + 1), px(SURF - 8, c + top - 1); // bud
}

static void scene(const in_t *in) {
    static bool ready;
    static uint32_t last_t;
    if (!ready || in->t < last_t) init(), ready = true; // a fresh farm each time the screen comes round
    last_t = in->t;
    if (!in->rest) {
        tt += 50, fr++;
        if (nd < DIG_N) credit += in->nkeys * DIGK;
        if (credit > 80) credit = 80;
        for (int k = 0; k < 3; k++) update_ant(&ants[k], in, k);
        if (hill_n < delivered / CELLS_PER_GRAIN && (fr & 1)) add_grain();
    }
    // glass frame
    for (int r = 0; r < H; r++) cv[r] = 1u | 1u << 31;
    cv[0] = cv[2] = cv[H - 1] = 0xFFFFFFFFu, cv[1] = 0xEEEEEEEFu | 1u << 31; // lid with air holes
    // sand: checker dither, solid top edge, minus the tunnels
    for (int r = SURF; r < H - 1; r++) {
        uint32_t m = (r == SURF) ? 0x7FFFFFFEu : (((r & 1) ? 0xAAAAAAAAu : 0x55555555u) & 0x7FFFFFFEu);
        cv[r] |= m & ~vis[r];
    }
    for (int c = 1; c < W - 1; c++) for (int i = 1; i <= hill_h[c]; i++) {
        int r = SURF - i;
        if (i == hill_h[c] || ((r + c) & 1)) px(r, c);
    }
    draw_plant();
    for (int k = 2; k >= 0; k--) draw_ant(&ants[k]);
}
