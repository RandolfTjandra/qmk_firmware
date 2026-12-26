// cat: a sleepy cat curled on a cushion above the ランドルフ kana.
// All shapes are drawn procedurally in 1/16-px fixed point (Q4) and rendered as clean
// 1-px outlines, back to front (each layer blanks what it covers, then draws its edge).
// Integer maths only.

#define Q 16             // fixed point: 1 px = 16
#define G 37             // first cushion row: the cat lies on row G-1 and above
#define KANA_SHIFT 10    // logo kana rows 33..117 drawn at 43..127

static uint32_t L[H];    // scratch mask for the current layer

static void layer_clear(void) { memset(L, 0, sizeof L); }
// outline = in the mask with a 4-neighbour outside; the cushion top counts as inside (no bottom edge)
static void layer_draw(int floor_row) {
    for (int r = 0; r < H; r++) {
        if (!L[r]) continue;
        uint32_t up = r > 0 ? L[r - 1] : 0, dn = r + 1 < H ? L[r + 1] : 0;
        if (r + 1 == floor_row) dn = ~0u;
        uint32_t m = L[r], in = m & up & dn & (m << 1 | 1u) & (m >> 1 | 0x80000000u);
        cv[r] = (cv[r] & ~m) | (m & ~in);
    }
}
static void lset(int r, int c) { if (r >= 0 && r < H && c >= 0 && c < W) L[r] |= 1u << c; }

// filled ellipse, centre and radii in Q4
static void ell(int cr, int cc, int ry, int rx, int clip_row) {
    int r0 = (cr - ry) / Q - 1, r1 = (cr + ry) / Q + 1;
    for (int r = r0; r <= r1; r++) {
        if (r >= clip_row) break;
        int dr = (r * Q + Q / 2 - cr) * 256 / ry;
        if (dr * dr > 65536) continue;
        for (int c = 0; c < W; c++) {
            int dc = (c * Q + Q / 2 - cc) * 256 / rx;
            if (dr * dr + dc * dc <= 65536) lset(r, c);
        }
    }
}
// capsule (thick segment), Q4
static void cap(int ar, int ac, int br, int bc, int rad) {
    int lo_r = (ar < br ? ar : br) - rad, hi_r = (ar > br ? ar : br) + rad;
    int lo_c = (ac < bc ? ac : bc) - rad, hi_c = (ac > bc ? ac : bc) + rad;
    int vr = br - ar, vc = bc - ac, l2 = vr * vr + vc * vc;
    for (int r = lo_r / Q - 1; r <= hi_r / Q + 1; r++)
        for (int c = lo_c / Q - 1; c <= hi_c / Q + 1; c++) {
            int pr = r * Q + Q / 2 - ar, pc = c * Q + Q / 2 - ac;
            int t = l2 ? (pr * vr + pc * vc) * 256 / l2 : 0;
            if (t < 0) t = 0;
            if (t > 256) t = 256;
            int dr = pr - vr * t / 256, dc = pc - vc * t / 256;
            if (dr * dr + dc * dc <= rad * rad) lset(r, c);
        }
}
// filled triangle, Q4 vertices
static long cross(int ar, int ac, int br, int bc, int pr, int pc) { return (long)(br - ar) * (pc - ac) - (long)(bc - ac) * (pr - ar); }
static void tri(int ar, int ac, int br, int bc, int cr, int cc) {
    int lo_r = ar, hi_r = ar, lo_c = ac, hi_c = ac;
    int vr[2] = {br, cr}, vc[2] = {bc, cc};
    for (int i = 0; i < 2; i++) {
        if (vr[i] < lo_r) lo_r = vr[i];
        if (vr[i] > hi_r) hi_r = vr[i];
        if (vc[i] < lo_c) lo_c = vc[i];
        if (vc[i] > hi_c) hi_c = vc[i];
    }
    for (int r = lo_r / Q - 1; r <= hi_r / Q + 1; r++)
        for (int c = lo_c / Q - 1; c <= hi_c / Q + 1; c++) {
            int pr = r * Q + Q / 2, pc = c * Q + Q / 2;
            long d1 = cross(ar, ac, br, bc, pr, pc), d2 = cross(br, bc, cr, cc, pr, pc), d3 = cross(cr, cc, ar, ac, pr, pc);
            bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
            if (!(neg && pos)) lset(r, c);
        }
}
static int lerp(int a, int b, int t) { return a + (b - a) * t / 256; }
static int clamp256(int v) { return v < 0 ? 0 : v > 256 ? 256 : v; }

// ---- state ----
enum { SLEEP, WAKING, WATCH, YAWN, SETTLE };
static int st = SLEEP, st_f = 0;   // state and frames in it
static int wake = 0;               // 0 asleep pose .. 256 head up (eased when used)
static int eyes = 0;               // 0 closed .. 256 open
static int fast_f = 0;             // frames of sustained fast typing
static int breath = 768;           // breath phase (1024 = one breath)
static int ear_f = 99, ear_side = 0, ear_gap = 0; // ear twitch
static int tail_f = 99, tail_wait = 90;           // tail-tip twitch
static int blink_f = 99, blink_wait = 60;
static uint32_t frozen[H]; static bool have_frozen = false;

static void scene(const in_t *in) {
    if (in->rest && have_frozen) { memcpy(cv, frozen, sizeof cv); return; } // asleep and still
    uint32_t f = in->t / 50;

    // ---- behaviour ----
    fast_f = in->wpm >= 45 && in->idle < 600 ? fast_f + 1 : (fast_f > 0 ? fast_f - 2 : 0);
    if (fast_f < 0) fast_f = 0;
    st_f++;
    int yawn = 0; // 0..256 mouth
    switch (st) {
        case SLEEP:
            if (wake > 0) wake -= 8;
            if (wake < 0) wake = 0;
            eyes = 0;
            if (fast_f > 24) st = WAKING, st_f = 0;
            break;
        case WAKING: // head lifts, then eyes open (a slow sleepy opening)
            wake += 10;
            if (wake >= 256) wake = 256;
            if (wake > 150) eyes += 20;
            if (eyes >= 256) eyes = 256, st = WATCH, st_f = 0, blink_f = 10, blink_wait = 50;
            break;
        case WATCH:
            if (in->idle > 1400) st = YAWN, st_f = 0;
            break;
        case YAWN: { // eyes squeeze shut, mouth opens wide and closes
            int k = st_f;
            eyes = clamp256(256 - k * 40);
            yawn = k < 8 ? 0 : k < 20 ? ease((k - 8) * 256 / 12) : k < 28 ? 256 : k < 40 ? 256 - ease((k - 28) * 256 / 12) : 0;
            if (k >= 44) st = SETTLE, st_f = 0;
            if (fast_f > 24 && k < 30) st = WAKING, st_f = 0;
            break;
        }
        case SETTLE:
            wake -= 7;
            eyes = 0;
            if (wake <= 0) wake = 0, st = SLEEP, st_f = 0;
            if (fast_f > 24) st = WAKING, st_f = 0;
            break;
    }
    int w = ease(clamp256(wake));
    // yawn: head tips back a little
    int yawn_tilt = st == YAWN ? (st_f < 8 ? ease(st_f * 32) : st_f < 32 ? 256 : st_f < 44 ? 256 - ease((st_f - 32) * 256 / 12) : 0) : 0;

    // blink while watching
    if (st == WATCH) {
        if (++blink_f >= blink_wait) blink_f = 0, blink_wait = 50 + hash(f * 7 + 3) % 70;
    }
    int eye_open = eyes;
    if (st == WATCH && blink_f < 4) eye_open = blink_f < 2 ? 0 : 128;

    // ear twitch on keypresses (not every key: at most every ~0.6 s)
    if (ear_gap > 0) ear_gap--;
    if (in->key && ear_gap == 0 && ear_f >= 8) ear_f = 0, ear_side = hash(f) & 1, ear_gap = 12;
    int ear = ear_f < 8 ? isin(ear_f * 64) : 0; // 0..256..0 over 8 frames
    if (ear < 0) ear = 0;
    if (ear_f < 99) ear_f++;

    // tail tip twitch now and then while asleep
    if (st == SLEEP && --tail_wait <= 0) tail_f = 0, tail_wait = 80 + hash(f * 13) % 120;
    int tail = tail_f < 20 ? isin(tail_f * 512 / 20) : 0; // up and back in 1 s
    if (tail_f < 99) tail_f++;

    // breathing: slow when asleep, a bit quicker when awake
    breath = (breath + (st == SLEEP || st == SETTLE ? 12 : 18)) & 1023;
    int b = (isin(breath) + 256) / 2;                     // 0..256
    int amp = 256 - w / 2;                                // smaller rise while sitting up
    int rise = b * amp / 256;                             // 0..256

    // ---- kana below ----
    for (int r = 33; r <= 117; r++) cv[r + KANA_SHIFT] = logo[r];

    // ---- cushion ----
    layer_clear();
    for (int r = G; r < G + 4; r++)
        for (int c = 1; c < 31; c++)
            if (!((r == G || r == G + 3) && (c == 1 || c == 30))) lset(r, c);
    layer_draw(-1);
    px(G + 1, 4), px(G + 1, 27); // little stitch dots
    px(G + 2, 4), px(G + 2, 27);

    // ---- body: a loaf clipped by the cushion ----
    int body_ry = 10 * Q + rise * 10 / 256, body_rx = 12 * Q + Q / 2 + rise * 5 / 256;
    layer_clear();
    ell((G - 5) * Q, 18 * Q, body_ry, body_rx, G);
    layer_draw(G);

    // ---- tail: wraps round the rear and lies along the cushion, tip curls up ----
    {
        int tip_lift = tail * 2 * Q / 256; // up to 2 px
        int pts[6][2] = {
            {(G - 4) * Q, 30 * Q},
            {(G - 2) * Q, 28 * Q},
            {(G - 2) * Q, 23 * Q},
            {(G - 2) * Q, 22 * Q + 8},
            {(G - 3) * Q - tip_lift / 3, 20 * Q + 8},
            {(G - 5) * Q - tip_lift, 20 * Q - tip_lift / 2},
        };
        layer_clear();
        for (int i = 0; i < 5; i++) cap(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], 28 - i * 2);
        layer_draw(G);
    }

    // ---- chest: grows as the head lifts (hidden behind the head when asleep) ----
    if (w > 0) {
        int cry = 2 * Q + w * 5 * Q / 256;
        layer_clear();
        ell(G * Q - cry * 2 / 3, 9 * Q + 8, cry, 6 * Q, G);
        layer_draw(G);
        // front paws
        layer_clear();
        ell((G - 1) * Q, 7 * Q + 8, Q + 4, 2 * Q, G);
        ell((G - 1) * Q, 12 * Q, Q + 4, 2 * Q, G);
        layer_draw(G);
    }

    // ---- head: a little pixel sprite, moved in whole pixels ----
    static const char *HEAD[11] = {
        ".#...........#.",
        ".##.........##.",
        ".#o#.......#o#.",
        ".#oo#######oo#.",
        "#ooooooooooooo#",
        "#ooooooooooooo#",
        "#ooooooooooooo#",
        "#ooooooooooooo#",
        ".#ooooooooooo#.",
        "..##ooooooo##..",
        "....#######....",
    };
    static const char *EAR_TW[4] = { // left ear flicked out and down (mirrored for the right)
        ".....",
        "#....",
        ".##..",
        ".#o##",
    };
    int orow = (G - 11) - (7 * w + 128) / 256 - (yawn_tilt > 128);
    int ocol = 1 + (w > 128);
    bool twl = ear > 96 && ear_side == 0, twr = ear > 96 && ear_side == 1;
    for (int r = 0; r < 11; r++)
        for (int c = 0; c < 15; c++) {
            char ch = HEAD[r][c];
            if (r < 4 && c < 5 && twl) ch = EAR_TW[r][c];
            if (r < 4 && c > 9 && twr) ch = EAR_TW[r][14 - c];
            if (ch == '#') px(orow + r, ocol + c);
            else if (ch == 'o') unpx(orow + r, ocol + c);
        }

    // ---- face ----
    int fr = orow + 5, fc = ocol + 7;
    for (int s = -1; s <= 1; s += 2) {
        int e0 = s < 0 ? fc - 4 : fc + 3; // 2-px wide eye: columns e0, e0+1
        if (eye_open < 48) { // closed: a soft downward curve
            px(fr, e0 - 1), px(fr + 1, e0), px(fr + 1, e0 + 1), px(fr, e0 + 2);
        } else if (eye_open < 140) { // a slit
            px(fr + 1, e0 - 1), px(fr + 1, e0), px(fr + 1, e0 + 1), px(fr + 1, e0 + 2);
        } else if (eye_open < 220) { // half open
            px(fr + 1, e0), px(fr + 1, e0 + 1), px(fr, e0), px(fr, e0 + 1);
        } else { // open
            px(fr - 1, e0), px(fr - 1, e0 + 1), px(fr, e0), px(fr, e0 + 1), px(fr + 1, e0), px(fr + 1, e0 + 1);
        }
    }
    // nose and mouth
    px(fr + 2, fc);
    if (yawn > 30) { // yawn: an open oval that grows
        int h = yawn * 5 / 512; // 0..2
        unpx(fr + 2, fc);
        px(fr + 2, fc - 1), px(fr + 2, fc + 1);
        for (int k = 0; k < h; k++) px(fr + 3 + k, fc - 2), px(fr + 3 + k, fc + 2);
        px(fr + 3 + h, fc - 1), px(fr + 3 + h, fc), px(fr + 3 + h, fc + 1);
    } else if (w > 128) { // awake: tiny mouth
        px(fr + 3, fc - 1), px(fr + 3, fc + 1);
    }
    memcpy(frozen, cv, sizeof cv), have_frozen = true;
}
