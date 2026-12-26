// candle: a single candle on a dish. Seated 32x128, integer maths only.
// The flame is an analytic teardrop (per-row centre + half width in 1/256 px) driven by a few
// slow sines, so it changes shape smoothly. Typing is "breath": it leans and flutters the flame.
// The candle burns down slowly; wax drips run down the side and stay.

#define CL 10           // candle body left col
#define CR 21           // candle body right col
#define BASE 116        // bottom row of the body (dish top)
#define TOP0 52         // starting top row
#define TOPMAX 100      // shortest stub
#define FH 23           // flame height (px)
#define FW 1150         // flame max half width (1/256 px)

typedef struct { int col, r0, len16, target16, edge; } drip_t;
static drip_t drips[9];
static int ndrips = 0, top = TOP0, burn_acc = 0, drip_clock = 0;
static int dist = 0, dist_t = 0;  // disturbance (0..4096), its target
static int gust = 0;              // slow gust phase
static int fl = 0;                // flicker phase clock
static int smoke_clock = 0, puff_due = 0;
typedef struct { int r16, c16, age, ph; } puff_t;
static puff_t puffs[24];
static uint32_t fno = 0;
static int inited = 0;

static void add_drip(int col, int len, int edge, int grown) {
    int slot = ndrips < 9 ? ndrips++ : (int)(hash(fno) % 9);
    drips[slot] = (drip_t){ col, top + 2, grown ? len * 16 : 0, len * 16, edge };
}

static int iabs(int v) { return v < 0 ? -v : v; }

static void scene(const in_t *in) {
    fno++;
    if (!inited) {
        inited = 1;
        add_drip(CL - 1, 9, 1, 1);  // a few old runs so it looks lived-in
        add_drip(CL + 9, 7, 0, 1);
        add_drip(CR + 1, 14, 1, 1);
    }
    bool live = !in->rest;
    if (live) {
        fl++;
        // breath: each key pushes the flame; it relaxes back
        dist_t += in->nkeys * 520 + in->wpm * 6;
        if (dist_t > 4096) dist_t = 4096;
        dist_t -= dist_t / 14 + 4; if (dist_t < 0) dist_t = 0;
        dist += (dist_t - dist) / 5;
        gust += 6 + dist / 160;
        // burning down
        burn_acc += 50 + in->nkeys * 120;
        if (burn_acc >= 9000) { burn_acc -= 9000; if (top < TOPMAX) top++; }
        // new drips: every ~7 s, sooner when the flame is disturbed
        drip_clock += 1 + dist / 700;
        if (drip_clock >= 140) {
            drip_clock = 0;
            uint32_t h = hash(fno * 13 + 7);
            int edge = (h & 3) != 0;
            int col = edge ? ((h >> 4) & 1 ? CL - 1 : CR + 1) : CL + 8 + (int)((h >> 5) % 3);
            if (top < TOPMAX - 4) add_drip(col, 5 + (int)((h >> 9) % 12), edge, 0);
        }
        for (int i = 0; i < ndrips; i++) {
            drip_t *d = &drips[i];
            if (d->len16 < d->target16) { d->len16 += (d->target16 - d->len16) / 14 + 1; if (d->len16 > d->target16) d->len16 = d->target16; }
        }
        // a curl of smoke now and then, and after a strong gust dies down
        smoke_clock++;
        // after a burst of typing ends, or by itself every 15-25 s
        if (in->wpm > 30) puff_due = 1;
        if ((puff_due && in->idle >= 900 && in->idle < 950) || (smoke_clock > 300 && hash(fno) % 100 == 0)) { smoke_clock = -24; puff_due = 0; }
    } else {
        // still pose: upright, unflickered, no smoke; drips finish instantly
        dist = dist_t = 0;
        memset(puffs, 0, sizeof puffs);
        smoke_clock = 0;
        for (int i = 0; i < ndrips; i++) drips[i].len16 = drips[i].target16;
    }

    // ---------------- flame parameters (all smooth) ----------------
    int fh256, fw, lean, wob, wph;
    if (live) {
        int calm = 256 - dist / 16; // 256 calm .. 0 wild
        if (calm < 0) calm = 0;
        fh256 = FH * 256 + isin(fl * 23) * 3 / 2 + isin(fl * 61 + 300) / 2 + isin(fl * 7) * 2
              - dist * 4 / 2 / 16;                               // breath shortens it
        fw = FW + isin(fl * 31 + 100) * 40 / 256 + isin(fl * 13) * 30 / 256 + dist / 12;
        lean = isin(fl * 5) * 90 / 256                           // ambient sway, about 1/3 px
             + (isin(gust) + 300) * dist / 256 / 22;      // breath pushes it one way (to the right) with gusts
        wob = 30 * calm / 256 + dist / 9;                          // flutter amount (1/256 px)
        wph = fl * (40 + dist / 40);
        (void)calm;
    } else {
        fh256 = FH * 256; fw = FW; lean = 0; wob = 0; wph = 0;
    }
    int fh = fh256 >> 8;

    // ---------------- dish ----------------
    for (int c = 4; c <= 27; c++) px(BASE, c);
    for (int c = 3; c <= 28; c++) px(BASE + 1, c);
    for (int c = 5; c <= 26; c++) px(BASE + 3, c);
    px(BASE + 2, 3); px(BASE + 2, 28); px(BASE + 2, 4); px(BASE + 2, 27);
    for (int c = 6; c <= 25; c++) if (bayer(c, BASE + 2) < 6) px(BASE + 2, c);
    for (int c = 8; c <= 23; c++) px(BASE + 4, c);

    // ---------------- candle body ----------------
    for (int r = top; r < BASE; r++) {
        for (int c = CL; c <= CR; c++) unpx(r, c);
        if (r <= top + 2) continue;
        for (int c = CL; c <= CR; c++) {
            // lit wax, rounded by a shadow on the right
            int k = c - CL; // 0..11 across: lit wax, shaded by vertical bands on the far side
            int on = k <= 4 || k == 11 || (k <= 6 && ((r + c) & 1)) || (k == 7 && ((r + c) & 3) == 0);
            if (on) px(r, c);
        }
    }
    // top: an ellipse rim with a dark melt pool
    for (int c = CL + 1; c < CR; c++) px(top, c);
    px(top + 1, CL); px(top + 1, CR);
    for (int c = CL + 1; c < CR; c++) unpx(top + 1, c);
    px(top + 2, CL); px(top + 2, CR);
    for (int c = CL + 1; c < CR; c++) px(top + 2, c);
    for (int c = CL + 1; c < CR; c++) unpx(top + 3, c);   // shadow under the lip
    // drips (stay on the candle; burnt away as the rim passes them)
    for (int i = 0; i < ndrips; i++) {
        drip_t *d = &drips[i];
        int len = d->len16 / 16;
        int r1 = d->r0 + len;
        if (r1 <= top + 2) continue;
        int ra = d->r0 > top + 2 ? d->r0 : top + 2;
        if (d->edge) {
            int c = d->col, out = c < CL ? -1 : 1;
            for (int r = ra; r <= r1; r++) px(r, c);
            px(r1 + 1, c); px(r1, c + out); px(r1 - 1, c + out); // bulb
        } else {
            for (int r = ra; r <= r1; r++) { px(r, d->col); unpx(r, d->col - 1); if (d->col + 1 < CR) unpx(r, d->col + 1); }
            px(r1 + 1, d->col); px(r1 + 2, d->col); px(r1 + 1, d->col + 1); px(r1, d->col - 1); unpx(r1 + 2, d->col - 1); unpx(r1 + 3, d->col);
        }
    }
    // wick: dark in the pool, a curved lit stub
    px(top + 1, 15); px(top, 15); px(top - 1, 15); px(top - 2, 16);

    // ---------------- flame ----------------
    // rows from the base (just above the wick root) up to the tip
    int base_r = top - 2;
    for (int y = 0; y <= fh + 1; y++) {
        int r = base_r - y;
        int s = y * 256 / (fh > 0 ? fh : 1); if (s > 256) s = 256;
        // teardrop profile
        int f;
        if (s < 70) f = 150 + 106 * isin(s * 256 / 70) / 256;       // rounded bottom
        else { int t = (s - 70) * 256 / 186; f = ((256 - t) * 3 + (256 - t * t / 256)) / 4; } // tapering, softly pointed top
        int hw = fw * f / 256;
        if (y == fh + 1) hw = 0;
        // centre: lean grows with height^2; flutter travels up the flame
        int cx = 16 * 256 - 128 + lean * s / 256 * s / 256 * 2 + wob * isin(wph - s * 3) / 256 * s / 256;
        for (int c = 6; c < 26; c++) {
            int d = c * 256 + 128 - cx;
            if (iabs(d) < hw) px(r, c); else if (iabs(d) <= hw + 256) unpx(r, c); // a dark margin keeps the shape crisp
        }
        // dark core: the lower middle of the flame
        if (y >= 1 && s < 100) {
            int chw = hw * (s < 50 ? 60 + s * 2 : 160 - (s - 50) * 3) / 256 - 120;
            if (chw > 0) for (int c = 6; c < 26; c++) { int d = c * 256 + 128 - (cx - 0); if (iabs(d) <= chw) unpx(r, c); }
        }
    }
    // the wick shows through the core
    px(top - 1, 15); px(top - 2, 16); px(top - 3, 16);

    // ---------------- smoke ----------------
    if (live) {
        int tip_r = base_r - fh - 1;
        int tip_c = (16 * 256 - 128 + lean * 2) >> 8;
        if (smoke_clock < 0) {
            for (int i = 0; i < 24; i++) if (!puffs[i].age) { puffs[i] = (puff_t){ (tip_r - 2) * 16, tip_c * 16, 1, 0 }; break; }
        }
        for (int i = 0; i < 24; i++) {
            puff_t *p = &puffs[i];
            if (!p->age) continue;
            p->age++;
            p->r16 -= 14 + p->age / 5;
            int h = (tip_r * 16 - p->r16) / 16; // height above the tip
            int sway = isin(h * 34 - (int)fno * 14 + p->ph) * (h + 4) / 256 / 4;
            int r = p->r16 / 16, c = p->c16 / 16 + sway;
            if (p->age > 46 || r < 0) { p->age = 0; continue; }
            int lvl = p->age < 20 ? 16 : (46 - p->age) * 16 / 26;
            if (bayer(c, r) < lvl) px(r, c);
        }
    }
}
