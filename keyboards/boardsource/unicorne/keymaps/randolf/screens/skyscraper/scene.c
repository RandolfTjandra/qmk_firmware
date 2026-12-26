// skyscraper: typing builds a tower. A tower crane on the roof brings window bays in on its
// trolley and lowers them into place; each finished floor the crane climbs. When the tower tops
// out the crane sinks away, a crown + antenna rise, and the camera pulls back to show the tower in
// a night skyline. Typing again after the hold demolishes it into a dust cloud, the camera pushes
// back in on the empty lot and the crane rises to start again. Integer maths only.

#define FLOORS 20
#define BAYS 3
#define PIECES (FLOORS * BAYS)
#define FH 5          // floor height (world px)
#define BW 5          // bay width
#define TX0 (-8)      // tower left edge (world x); tower spans -8..7
#define TOPY (FLOORS * FH)
#define HANG 8        // carried piece bottom sits this far above the crane base
#define PARKX 9
#define OFFX 21       // trolley x when it is off the right edge
#define SCALE_OUT 128 // skyline zoom (256 = 1:1)

enum { BUILD, TOPOUT, ZOOMOUT, HOLD, DEMO, ZOOMIN, CRANEUP };
enum { S_IDLE, S_OUT, S_IN, S_DOWN, S_UP, S_PARK };

static int  ph = BUILD, ph_t, placed, queue, seed = 1;
static int  seg = S_IDLE, seg_k, seg_len, tx16 = PARKX * 16, from16, to16, hook_y, hook_from, trip_b0, trip_n;
static int  craneB16, craneFrom16, climb_k = -1; // crane base (world y * 16) and its climb tween
static int  crane_hide;                           // how far the crane is sunk into the roof (0 = fully up)
static int  crown;                                // 0..14 how far the crown/antenna has risen
static int  S_ = 256, hold_keys, hold_ep, sway_k;
static int  clipY = -1000, yoff, xjit;

// ---- world -> screen (camera anchored at the ground centre) ----
static int fl8(int v) { return v >= 0 ? v >> 8 : -((-v + 255) >> 8); }
static int cx(int x) { return 16 + fl8(x * S_) + xjit; }
static int ry(int y) { return 123 - fl8((y + yoff) * S_); }
static void wfill(int x0, int y0, int x1, int y1, int level) { // world rect, inclusive; level 0..16 dither
    if (y0 < clipY) y0 = clipY;
    if (y1 < y0) return;
    int c0 = cx(x0), c1 = cx(x1), r0 = ry(y1), r1 = ry(y0);
    if (r1 > 123) r1 = 123;
    for (int r = r0; r <= r1; r++)
        for (int c = c0; c <= c1; c++)
            if (level >= 16 || bayer(c, r) < level) px(r, c);
}
static void wpx(int x, int y) { wfill(x, y, x, y, 16); }
static void wclear(int x0, int y0, int x1, int y1) {
    int c0 = cx(x0), c1 = cx(x1), r0 = ry(y1), r1 = ry(y0);
    for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) unpx(r, c);
}
static int tw(int a, int b, int k, int n) { if (k >= n) return b; return a + (b - a) * ease(k * 256 / n) / 256; }

// ---- the tower ----
static bool has(int f, int b) { return f >= 0 && f < FLOORS && b >= 0 && b < BAYS && f * BAYS + b < placed; }
static bool win_lit(int id) { return hash(id * 2654435761u + (uint32_t)seed) % 100 < 72; }
static void bay(int x0, int y0, bool lit, int gl, bool L, bool R, bool T, bool B) {
    // edges: outer edges full, shared inner edges fade out as we zoom out (gl)
    wfill(x0, y0, x0, y0 + FH, L ? 16 : gl);
    wfill(x0 + BW, y0, x0 + BW, y0 + FH, R ? 16 : gl);
    wfill(x0, y0 + FH, x0 + BW, y0 + FH, T ? 16 : gl);
    wfill(x0, y0, x0 + BW, y0, B ? 16 : gl);
    if (lit) wfill(x0 + 2, y0 + 2, x0 + 3, y0 + 3, 16);
}
static void tower(void) {
    int gl = S_ >= 232 ? 16 : S_ <= 150 ? 0 : (S_ - 150) * 16 / 82;
    for (int f = 0; f < FLOORS; f++)
        for (int b = 0; b < BAYS; b++)
            if (has(f, b)) {
                int id = f * BAYS + b;
                bool lit = win_lit(id);
                if (ph == HOLD && !(hold_ep & 0x8000) && hash(hold_ep * 31 + 7) % PIECES == (uint32_t)id) lit = !lit;
                bay(TX0 + b * BW, f * FH, lit, gl, !has(f, b - 1), !has(f, b + 1), !has(f + 1, b), true);
            }
}
static void crown_draw(void) { // crown block + antenna, rising out of the roof
    if (crown <= 0) return;
    int sv = clipY; clipY = TOPY + 1;
    int o = crown - 14; // 0 when fully up
    wfill(-5, TOPY + 1 + o, -5, TOPY + 5 + o, 16); wfill(4, TOPY + 1 + o, 4, TOPY + 5 + o, 16);
    wfill(-5, TOPY + 5 + o, 4, TOPY + 5 + o, 16);
    wfill(-2, TOPY + 3 + o, 1, TOPY + 3 + o, 16);
    wfill(-1, TOPY + 6 + o, 0, TOPY + 9 + o, 16);
    wfill(-1, TOPY + 10 + o, -1, TOPY + 14 + o, 16);
    clipY = sv;
}

// ---- neighbours (part of the night skyline) ----
typedef struct { int8_t x0, x1, h, ant; } bld_t;
static const bld_t city[] = {
    {-40, -33, 40, 0}, {-31, -25, 58, 1}, {-23, -12, 22, 0}, {12, 21, 32, 0}, {23, 30, 70, 1}, {32, 40, 44, 0},
};
static void neighbour(const bld_t *b, int k) {
    int x0 = b->x0, x1 = b->x1, h = b->h;
    wfill(x0, 0, x0, h, 16); wfill(x1, 0, x1, h, 16); wfill(x0, h, x1, h, 16);
    for (int y = 3; y + 2 < h; y += 5)
        for (int x = x0 + 2; x + 1 < x1; x += 4)
            if (hash((uint32_t)(k * 977 + y * 31 + x + 64)) % 100 < 45) wfill(x, y, x + 1, y + 1, 16);
    if (b->ant) wfill((x0 + x1) / 2, h + 1, (x0 + x1) / 2, h + 7, 16);
}

// ---- the crane (only drawn at 1:1) ----
static void wline(int x0, int y0, int x1, int y1) { // world-space line at 1:1, honours clipY
    int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
    for (;;) { wpx(x0, y0); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 > -dy) e -= dy, x0 += sx; if (e2 < dx) e += dx, y0 += sy; }
}
static void crane(void) {
    int B = (craneB16 + 8) >> 4, Bc = B - crane_hide;
    int sv = clipY; clipY = crane_hide ? (ph == TOPOUT ? TOPY + 1 : B) : -1000;
    for (int y = Bc; y < Bc + 22; y++) { // mast: two rails + zig-zag, behind any bay already placed
        if (y >= 0 && has(y / FH, 1)) continue;
        wpx(-2, y); wpx(1, y);
        wpx(((y - Bc) & 2) ? 0 : -1, y);
    }
    int J = Bc + 22; // jib bottom chord: a flat-top lattice jib, 3 rows
    for (int x = -11; x <= 17; x++) {
        wpx(x, J); wpx(x, J + 2);
        if (((x + 11) % 3) == 0) wpx(x, J + 1);
    }
    wpx(-2, J + 3); wpx(1, J + 3); wfill(-1, J + 3, 0, J + 4, 16); // mast head
    wfill(-11, J - 3, -8, J - 1, 16);                              // counterweight
    wfill(2, J - 3, 5, J - 1, 16); unpx(ry(J - 2), cx(4));         // cab with a window
    // trolley, cable, hook, and the carried bays
    int tx = (tx16 + 8) >> 4;
    int sw = 0;
    if (seg == S_DOWN && seg_len > 1) { // a decaying swing after the trolley stops, gone by touchdown
        int rem = (seg_len - seg_k) * 256 / seg_len;
        sw = (isin(seg_k * 1024 / seg_len + 256) * rem / 256 * 3 / 2) / 256;
    }
    wfill(tx - 1, J - 1, tx + 1, J - 1, 16);
    int hy = hook_y - crane_hide; // world y of the carried piece's bottom (or of the empty hook)
    bool carrying = seg == S_IN || seg == S_DOWN;
    int top = carrying ? hy + FH + 3 : hy;
    // cable (slanted by the swing)
    wline(tx, J - 2, tx + sw, top);
    if (carrying) {
        int hx = tx + sw, w = trip_n * BW;
        int x0 = hx - w / 2;
        wpx(hx, top - 1);
        wline(hx, top - 1, x0 + 1, hy + FH + 1);
        wline(hx, top - 1, x0 + w - 1, hy + FH + 1);
        for (int i = 0; i < trip_n; i++) {
            int id = (placed + i);
            int bx = x0 + i * BW;
            wclear(bx, hy, bx + BW, hy + FH);
            bay(bx, hy, win_lit(id), 16, i == 0, true, true, true);
        }
    } else {
        wpx(tx, top - 1); wpx(tx + 1, top - 2); // empty hook
    }
    clipY = sv;
}

// ---- moon + stars, revealed as the camera pulls back ----
static void sky(int z) { // z 0..16
    if (z <= 0) return;
    for (int r = 6; r <= 22; r++)
        for (int c = 16; c <= 31; c++) {
            int a = (r - 14) * (r - 14) + (c - 24) * (c - 24), b = (r - 12) * (r - 12) + (c - 27) * (c - 27);
            if (a <= 40 && b > 34 && bayer(c, r) < z) px(r, c);
        }
    static const uint8_t st[][2] = {{5, 4}, {12, 11}, {20, 2}, {27, 14}, {9, 21}, {33, 7}, {38, 26}, {44, 17}, {16, 30}, {50, 3}, {29, 23}, {3, 15}};
    for (int i = 0; i < 12; i++)
        if (z * 12 > (i + 1) * 15) px(st[i][0], st[i][1]);
}

// ---- dust cloud in screen space (used at the skyline zoom) ----
static void dust(int g, int dens, int drift) { // g 0..256 growth, dens 0..16, drift = rows risen while fading
    if (dens <= 0) return;
    for (int i = 0; i < 14; i++) {
        uint32_t h = hash(i * 7919 + 13);
        int dx = (int)(h % 25) - 12, up = (int)(h >> 8) % 14, rad = 3 + (int)(h >> 16) % 4;
        int ccol = 16 + dx * g / 256 * 5 / 4, crow = 122 - up * g / 256 - drift * (1 + (int)(h >> 24) % 3) / 2, rr = 1 + rad * g / 256;
        int r2 = rr * rr;
        for (int r = crow - rr; r <= crow + rr; r++)
            for (int c = ccol - rr; c <= ccol + rr; c++) {
                if (r > 123) continue;
                int d2 = (r - crow) * (r - crow) + (c - ccol) * (c - ccol);
                if (d2 > r2) continue;
                int lv = dens * (r2 - d2) * 3 / (r2 * 2) + 1; if (lv > dens) lv = dens;
                if (bayer(c, r) < lv) px(r, c); else if (d2 * 3 < r2 * 2) unpx(r, c);
            }
    }
}

// ---- state machine ----
static int seglen(int base) { int n = base * 4 / (4 + queue); return n < 1 ? 1 : n; }
static void start_seg(int s, int base) { seg = s, seg_k = 0, seg_len = seglen(base); }
static void start_trip(void) {
    trip_b0 = placed % BAYS;
    trip_n = BAYS - trip_b0;
    if (trip_n > queue) trip_n = queue;
    queue -= trip_n;
    from16 = tx16, to16 = OFFX * 16;
    hook_from = hook_y;
    start_seg(S_OUT, 5);
}
static void snap_build(void) { // rest arrived mid-work: finish everything at once
    if (seg == S_IN || seg == S_DOWN) placed += trip_n;
    placed += queue; queue = 0;
    if (placed > PIECES) placed = PIECES;
    seg = S_IDLE, tx16 = PARKX * 16, sway_k = 0, climb_k = -1;
    craneB16 = (placed / BAYS < FLOORS ? placed / BAYS : FLOORS - 1) * FH * 16;
    hook_y = (craneB16 >> 4) + HANG + 8;
    if (placed >= PIECES) ph = HOLD, S_ = SCALE_OUT, crown = 14, crane_hide = 99, hold_keys = 0, ph_t = 0;
}

static void step(const in_t *in) {
    int B = (craneB16 + 8) >> 4;
    int hang_y = B + HANG, up_y = B + HANG + 8;
    if (ph != BUILD || placed < PIECES) { queue += in->nkeys; if (queue > 12) queue = 12; }
    if (ph == HOLD) hold_keys += in->nkeys;
    if (in->rest) {
        if (ph == BUILD) { if (seg != S_IDLE || queue || climb_k >= 0) snap_build(); }
        else if (ph == TOPOUT || ph == ZOOMOUT) ph = HOLD, S_ = SCALE_OUT, crown = 14, crane_hide = 99, hold_keys = 0;
        else if (ph == DEMO || ph == ZOOMIN || ph == CRANEUP) {
            ph = BUILD, placed = 0, S_ = 256, crane_hide = 0, crown = 0, craneB16 = 0, seg = S_IDLE, tx16 = PARKX * 16, hook_y = HANG + 8;
            seed++, snap_build(); // keys typed during the demolition already count for the new tower
        }
        if (ph == HOLD) hold_ep |= 0x8000; // freeze the window flicker
        return;
    }
    ph_t++;
    if (climb_k >= 0) { // crane climbs a floor: ease with a little overshoot
        climb_k++;
        int tgt = (placed / BAYS) * FH * 16, n = 10;
        if (climb_k >= n) craneB16 = tgt, climb_k = -1;
        else { int e = ease(climb_k * 256 / n); craneB16 = craneFrom16 + (tgt - craneFrom16) * e / 256 + (isin(climb_k * 512 / n) * 12 >> 8); }
    }
    if (sway_k > 0) sway_k--;
    switch (ph) {
    case BUILD:
        if (seg == S_IDLE || seg == S_PARK) {
            if (queue > 0 && placed < PIECES) { if (seg == S_PARK) tx16 = tw(from16, to16, seg_k, seg_len); start_trip(); }
            else if (seg == S_PARK) { seg_k++; tx16 = tw(from16, to16, seg_k, seg_len); hook_y = tw(hook_from, up_y, seg_k, seg_len); if (seg_k >= seg_len) seg = S_IDLE; }
            else hook_y = up_y;
            if (placed >= PIECES && seg == S_IDLE && climb_k < 0) ph = TOPOUT, ph_t = 0;
            break;
        }
        seg_k++;
        if (seg == S_OUT) {
            tx16 = tw(from16, to16, seg_k, seg_len); hook_y = tw(hook_from, up_y, seg_k, seg_len);
            if (seg_k >= seg_len) {
                int w = trip_n * BW;
                from16 = OFFX * 16, to16 = (TX0 + trip_b0 * BW + w / 2) * 16;
                hook_y = hang_y;
                start_seg(S_IN, 8);
            }
        } else if (seg == S_IN) {
            tx16 = tw(from16, to16, seg_k, seg_len); hook_y = hang_y;
            if (seg_k >= seg_len) { hook_from = hang_y; sway_k = 10; start_seg(S_DOWN, 6); }
        } else if (seg == S_DOWN) {
            int tgt = (placed / BAYS) * FH;
            hook_y = tw(hook_from, tgt, seg_k, seg_len);
            if (seg_k >= seg_len) {
                placed += trip_n; sway_k = 0;
                if (placed % BAYS == 0 && placed < PIECES) craneFrom16 = craneB16, climb_k = 0;
                hook_from = hook_y; start_seg(S_UP, 4);
                hook_y += 3; // hook springs up a touch on release
            }
        } else if (seg == S_UP) {
            hook_y = tw(hook_from + 3, up_y, seg_k, seg_len);
            if (seg_k >= seg_len) {
                hook_y = up_y;
                if (queue > 0 && placed < PIECES) start_trip();
                else { from16 = tx16, to16 = PARKX * 16, hook_from = hook_y; start_seg(S_PARK, 10); }
            }
        }
        break;
    case TOPOUT:
        crane_hide = ph_t >= 14 ? 99 : ease(ph_t * 256 / 14) * 32 / 256;
        crown = ph_t < 10 ? 0 : ph_t >= 24 ? 14 : ease((ph_t - 10) * 256 / 14) * 14 / 256;
        if (ph_t >= 30) ph = ZOOMOUT, ph_t = 0;
        break;
    case ZOOMOUT:
        S_ = 256 - ease(ph_t * 256 / 36) * (256 - SCALE_OUT) / 256;
        if (ph_t >= 36) S_ = SCALE_OUT, ph = HOLD, ph_t = 0, hold_keys = 0, hold_ep = 0;
        break;
    case HOLD:
        hold_ep = ph_t / 12;
        if (ph_t >= 50 && hold_keys > 0) ph = DEMO, ph_t = 0;
        break;
    case DEMO:
        if (ph_t >= 62) {
            ph = ZOOMIN, ph_t = 0, placed = 0, crown = 0, seed++;
        }
        break;
    case ZOOMIN:
        S_ = SCALE_OUT + ease(ph_t * 256 / 30) * (256 - SCALE_OUT) / 256;
        if (ph_t >= 30) S_ = 256, ph = CRANEUP, ph_t = 0, craneB16 = 0, crane_hide = 32, seg = S_IDLE, tx16 = PARKX * 16, hook_y = HANG + 8;
        break;
    case CRANEUP:
        crane_hide = 32 - ease(ph_t * 256 / 16) * 32 / 256;
        if (ph_t >= 16) crane_hide = 0, ph = BUILD, ph_t = 0;
        break;
    }
}

static bool inited;
static void scene(const in_t *in) {
    if (!inited) inited = true, hook_y = HANG + 8;
    step(in);
    // sky
    sky(S_ >= 240 ? 0 : (240 - S_) * 16 / (240 - SCALE_OUT) > 16 ? 16 : (240 - S_) * 16 / (240 - SCALE_OUT));
    // neighbours
    for (int i = 0; i < (int)(sizeof city / sizeof city[0]); i++) neighbour(&city[i], i);
    // the tower (sinking while demolished)
    int dg = 0, dd = 0, dr = 0;
    if (ph == DEMO) {
        int t = ph_t;
        xjit = (t < 16 && (t & 2)) ? ((t & 4) ? 1 : -1) : 0;
        if (t >= 8) { int k = t - 8 > 26 ? 26 : t - 8; yoff = -(TOPY + 16) * k * k / (26 * 26); }
        clipY = -yoff; // nothing below the ground
        dg = t < 6 ? 0 : t >= 36 ? 256 : ease((t - 6) * 256 / 30);
        dd = t < 6 ? 0 : t < 40 ? 14 : t >= 60 ? 0 : 14 - (t - 40) * 14 / 20;
        dr = t > 34 ? (t - 34) / 3 : 0;
    }
    // clear the tower footprint so neighbours never show through it
    if (placed) { int top = ((placed + BAYS - 1) / BAYS) * FH; wclear(TX0, 0 > clipY ? 0 : clipY, TX0 + BAYS * BW, top); }
    tower();
    crown_draw();
    if (ph == HOLD && !(hold_ep & 0x8000) && (ph_t % 24) >= 20) wclear(-1, TOPY + 14, -1, TOPY + 14);
    xjit = 0, yoff = 0, clipY = -1000;
    if (ph == BUILD || ph == CRANEUP || (ph == TOPOUT && crane_hide < 99)) crane();
    dust(dg, dd, dr);
    // ground + kerb dashes
    cv[124] = 0xFFFFFFFFu;
    for (int c = 0; c < W; c++) if (((c - cx(0)) & 3) == 0) px(126, c);
}
