// knitting: two needles crossed in an X at the top knit a scarf, one stitch per keypress. The
// stitches are 1-bit knit "V"s; a colourwork motif (ランドルフ, then hearts and stripes) is knitted
// into the fabric as bold stitches. Each finished row drops the fabric down; when the scarf
// reaches the bottom it is cast off, the needles lift away and it slides off the screen, then
// fresh needles come down with a new cast-on. A ball of yarn at the top turns and shrinks.
// Integer maths only.

#define SW 7           // stitches across
#define CW 4           // stitch cell width (px)
#define CH 3           // stitch cell height (px)
#define ROWS 34        // rows of stitches per scarf
#define FX 2           // fabric left column
#define TOP0 18        // screen row of the newest fabric row
#define TOTAL (SW * ROWS)

// motifs, as they read top-to-bottom on the finished scarf ('#' = bold contrast stitch)
static const char *const name_rows[ROWS] = {
    "..###..", ".......", ".#####.", ".....#.", "....#..", "..##...", ".......", // ラ
    ".#.....", "..#..#.", ".....#.", "....#..", "...#...", ".##....", ".......", // ン
    "..#.#.#", "..#...#", "..##...", "..#.#..", "..#....", "..#....", ".......", // ド
    ".#.#...", ".#.#...", ".#.#...", ".#.#..#", ".#.#.#.", "#..##..", ".......", // ル
    ".#####.", ".....#.", ".....#.", "....#..", "...#...", ".##....",            // フ
};
static const char *const heart_rows[ROWS] = {
    "#######", ".......", "#######", ".......",
    ".##.##.", "#######", "#######", ".#####.", "..###..", "...#...", ".......", ".......",
    ".......", "#######", ".......", ".......", ".......",
    ".##.##.", "#######", "#######", ".#####.", "..###..", "...#...", ".......", ".......",
    ".......", "#######", ".......", ".......", ".......",
    ".......", "#######", ".......", "#######",
};

enum { KNIT, BINDOFF, LIFT, SLIDE, NEWSET };
static int ph = KNIT, ph_t, done, scarf, queue;
static int click;            // frames left of the needle jab
static int drop;             // fabric drop animation (frames left)
static int jx16 = (FX + SW * CW) * 16, jfrom16, jto16, jk = -1; // needle junction x (eased)
static int lift;             // needles lifted (px)
static int slide;            // scarf slid down (px)
static int spin;             // yarn ball turn

static bool bold(int sc, int krow, int s) { // knitted row krow (0 = first = bottom), stitch s (0 = left)
    const char *const *m = sc & 1 ? heart_rows : name_rows;
    return m[ROWS - 1 - krow][s] == '#';
}
static void stitch(int r, int c, bool b) { // a V in a 4x3 cell; bold ones are filled
    if (b) {
        // lettering keeps a notch so strokes stay apart; hearts and stripes are solid
        for (int i = 0; i < 4; i++) px(r, c + i), px(r + 1, c + i);
        if (scarf & 1) for (int i = 0; i < 4; i++) px(r + 2, c + i);
        else px(r + 2, c + 1), px(r + 2, c + 2);
    } else {
        px(r, c), px(r + 1, c + 1), px(r + 2, c + 2), px(r + 1, c + 3), px(r, c + 4); // the V's right arm ends on the next cell's corner
    }
}
static void needle(int r0, int c0, int dir, int len) { // from the crossing (r0,c0) up and out, dir = +1 right / -1 left
    int tr = r0 + 1, tc = c0 - dir * 3;                // tip pokes past the crossing
    int er = r0 - len * 3 / 8, ec = c0 + dir * len;    // knob end
    { // the shaft, with a dark gap under it so it reads against the fabric
        int a = tr, b = tc, dr = abs(er - tr), dc = abs(ec - tc), sr = tr < er ? 1 : -1, sc = tc < ec ? 1 : -1, e = dc - dr;
        for (;;) { unpx(a + 1, b); px(a, b); if (a == er && b == ec) break; int e2 = 2 * e; if (e2 > -dr) e -= dr, b += sc; if (e2 < dc) e += dc, a += sr; }
    }
    px(er, ec), px(er - 1, ec), px(er, ec + dir), px(er - 1, ec + dir), px(er - 1, ec - 0); // knob
    px(er - 2, ec + dir), px(er + 1, ec);
}
static void ball(int left) { // yarn ball, radius shrinks as the yarn is used
    int R = 2 + left * 4 / TOTAL, rr = 4, cc = 28, R2 = R * R + R;
    for (int r = rr - R; r <= rr + R; r++)
        for (int c = cc - R; c <= cc + R; c++) {
            int d2 = (r - rr) * (r - rr) + (c - cc) * (c - cc);
            if (d2 > R2) continue;
            bool edge = d2 > (R - 1) * (R - 1) + (R - 1);
            if (edge || ((r * 2 + c + spin) % 3 == 0)) px(r, c);
        }
}

static void reset_scarf(void) { done = 0, jx16 = (FX + SW * CW) * 16, jk = -1, drop = 0, click = 0, scarf++; }

static void step(const in_t *in) {
    if (ph != KNIT || done < TOTAL) { queue += in->nkeys; if (queue > 8) queue = 8; }
    if (in->rest) { // settle into a still pose
        if (ph == KNIT) {
            done += queue; queue = 0; if (done > TOTAL) done = TOTAL;
            click = 0, drop = 0, jk = -1;
            jx16 = (done >= TOTAL ? FX - 2 : FX + (SW - done % SW) * CW) * 16;
        } else { reset_scarf(); ph = KNIT, lift = 0, slide = 0; }
        return;
    }
    ph_t++;
    if (click) click--;
    if (drop) drop--;
    if (jk >= 0) { jk++; int n = 5; jx16 = jk >= n ? jto16 : jfrom16 + (jto16 - jfrom16) * ease(jk * 256 / n) / 256; if (jk >= n) jk = -1; }
    switch (ph) {
    case KNIT:
        if (queue > 0 && done < TOTAL && drop < 2) {
            queue--, done++, click = 3, spin++;
            int n = done % SW;
            jfrom16 = jx16;
            if (n == 0) { // row finished: fabric drops, needles slide back to the right end
                drop = 4;
                jto16 = (FX + SW * CW) * 16;
                if (done >= TOTAL) jto16 = (FX - 2) * 16;
            } else jto16 = (FX + (SW - n) * CW) * 16;
            jk = 0;
        }
        if (done >= TOTAL && !drop && jk < 0) ph = BINDOFF, ph_t = 0;
        break;
    case BINDOFF: if (ph_t >= 14) ph = LIFT, ph_t = 0; break;
    case LIFT: lift = ease(ph_t * 256 / 12) * 30 / 256; if (ph_t >= 12) ph = SLIDE, ph_t = 0; break;
    case SLIDE: slide = ph_t * ph_t * 140 / (26 * 26); if (ph_t >= 26) ph = NEWSET, ph_t = 0, reset_scarf(); break;
    case NEWSET:
        lift = 30 - ease(ph_t * 256 / 14) * 30 / 256; slide = 0;
        if (ph_t >= 14) lift = 0, ph = KNIT, ph_t = 0;
        break;
    }
}

static void scene(const in_t *in) {
    step(in);
    int rows_done = done / SW, part = done % SW;
    // knitted row k sits (rows_done - k) cells below TOP0, the slot of the row being knitted;
    // a finished row eases the whole fabric down by one cell
    int doff = drop ? -(CH * drop / 4) : 0;
    int base = TOP0 + doff + slide;
    for (int k = 0; k < rows_done; k++) {
        int r = base + (rows_done - k) * CH;
        if (r >= H) continue;
        for (int s = 0; s < SW; s++) stitch(r, FX + s * CW, bold(scarf, k, s));
    }
    for (int s = SW - part; s < SW && part; s++) stitch(base, FX + s * CW, bold(scarf, rows_done, s));
    if (done > 0) { // cast-on fringe under the first row
        int fr = base + rows_done * CH + CH;
        for (int s = 0; s <= SW; s++) {
            int c = FX + s * CW - (s == SW);
            for (int i = 0; i < 3; i++) px(fr + i, c);
            px(fr + 3, c + ((s & 1) ? 1 : -1));
        }
    }
    if (ph == BINDOFF || ph == LIFT || ph == SLIDE) { // cast-off chain, then the top fringe
        int r = base + CH - 1;
        int upto = ph == BINDOFF ? ph_t * (SW * CW) / 14 : SW * CW;
        for (int c = 0; c < upto; c++) { int cc = FX + SW * CW - 1 - c; px(r, cc); if (cc & 1) px(r - 1, cc); }
        if (ph != BINDOFF)
            for (int s = 0; s <= SW; s++) { int c = FX + s * CW - (s == SW); for (int i = 2; i <= 4; i++) px(r - i, c); px(r - 5, c + ((s & 1) ? 1 : -1)); }
    }
    // needles crossed at the working stitch, yarn strand, ball
    int jc = (jx16 + 8) >> 4, jr = TOP0 - 3 - lift + (click >= 2 ? 1 : 0);
    needle(jr, jc + (click >= 2 ? -1 : 0), +1, 16);
    needle(jr, jc, -1, 16);
    if (ph == KNIT || ph == BINDOFF) line(jr - 1, jc, 8, 24);
    ball(ph == KNIT || ph == BINDOFF ? TOTAL - done : ph == NEWSET ? TOTAL * ease(ph_t * 256 / 14) / 256 : 0);
}
