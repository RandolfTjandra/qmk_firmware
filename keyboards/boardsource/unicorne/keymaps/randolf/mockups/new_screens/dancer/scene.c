// dancer: a woman in a party dress dancing under a disco ball, in silhouette.
// A jointed figure: one pose per beat, eased between; the arms are solved from the hands (IK),
// the ponytail and the skirt hem follow on springs. Every fourth phrase the light flips and she
// is a black shape against a lit wall. Whole-number maths only; positions are Q4 (1 px = 16).
#define Q 16
#define FLOOR 116

typedef struct {
    int8_t hip, chest, head;   // sideways, px from the centre line
    int8_t hipt, sht;          // tilt of the hips / shoulders: how much lower the right side is
    int8_t lx, ly, rx, ry;     // hands, px from the middle of the shoulders (y < 0 = up)
    int8_t lf, lfy, rf, rfy;   // feet: px from the centre line, px off the floor
    int8_t lk, rk;             // knees: px sideways from the straight leg
} pose_t;

static const pose_t dance[32] = {
    // 1: groove. Hips side to side, forearms swinging
    {-3,  1,  1, -2,  2, -12,  3,  13, -8, -5, 0,  6, 1,  0, -3},
    { 3, -1, -1,  2, -2, -13, -8,  12,  3, -6, 1,  5, 0,  3,  0},
    {-3,  1,  1, -2,  2, -12,  3,  13, -8, -5, 0,  6, 1,  0, -3},
    { 3, -1, -1,  2, -2, -13, -8,  12,  3, -6, 1,  5, 0,  3,  0},
    {-4,  1,  2, -2,  2, -12,  5,  14,-11, -5, 0,  8, 0,  0, -3},
    { 4, -1, -2,  2, -2, -14,-11,  12,  5, -8, 0,  5, 0,  3,  0},
    {-4,  1,  2, -2,  2, -12,  5,  14,-11, -5, 0,  8, 0,  0, -3},
    { 3, -1, -1,  2, -2, -13,-13,  13,-13, -7, 0,  5, 0,  3,  0},
    // 2: hands up, swaying overhead
    {-3,  1,  2, -2,  1,  -3,-22,   8,-20, -5, 0,  6, 1,  0, -3},
    { 3, -1, -2,  2, -1,  -8,-20,   3,-22, -6, 1,  5, 0,  3,  0},
    {-3,  1,  2, -2,  1,  -3,-22,   8,-20, -5, 0,  6, 1,  0, -3},
    { 3, -1, -2,  2, -1,  -8,-20,   3,-22, -6, 1,  5, 0,  3,  0},
    {-4,  2,  3, -2,  2,  -2,-21,  10,-18, -5, 0,  7, 0,  0, -4},
    { 4, -2, -3,  2, -2, -10,-18,   2,-21, -7, 0,  5, 0,  4,  0},
    {-4,  2,  3, -2,  2,  -2,-21,  10,-18, -5, 0,  7, 0,  0, -4},
    { 2, -1, -1,  2, -1,  -9, 13,   8,-20, -6, 0,  5, 0,  2,  0},
    // 3: one hand on the hip, the other pumping; then the other side
    { 3, -1,  0,  2, -2,  -7, 17,  10,-20, -7, 0,  4, 0,  3,  0},
    { 1,  0,  1,  1,  1,  -7, 17,  13, -7, -7, 0,  4, 1,  2,  1},
    { 3, -1,  0,  2, -2,  -7, 17,  10,-20, -7, 0,  4, 0,  3,  0},
    { 0,  0,  0,  0,  0,  -9,  2,   9,  2, -5, 0,  5, 0,  1, -1},
    {-3,  1,  0, -2,  2, -10,-20,   7, 17, -4, 0,  7, 0,  0, -3},
    {-1,  0, -1, -1, -1, -13, -7,   7, 17, -4, 1,  7, 0, -1, -2},
    {-3,  1,  0, -2,  2, -10,-20,   7, 17, -4, 0,  7, 0,  0, -3},
    { 0,  0,  0,  0,  0, -10,  4,  10,  4, -4, 0,  4, 0,  1, -1},
    // 4: a full turn with the arms up, land in a pose, and step out of it
    { 0,  0,  0,  0,  0,  -5,-21,   5,-21, -2, 0,  2, 0,  0,  0},
    { 0,  0,  0,  0,  0,  -5,-21,   5,-21, -2, 0,  2, 0,  0,  0},
    { 4, -2, -2,  3, -3,  -7, 17,  11,-19, -8, 0,  4, 0,  3,  0},
    { 4, -2, -2,  3, -3,  -7, 17,  11,-19, -8, 0,  4, 0,  3,  0},
    {-3,  1,  1, -2,  2, -12, -2,  12, -2, -5, 0,  7, 1,  0, -3},
    { 3, -1, -1,  2, -2, -12, -2,  12, -2, -7, 1,  5, 0,  3,  0},
    {-3,  1,  1, -2,  2, -13,-13,  13,-13, -5, 0,  6, 0,  0, -3},
    { 3, -1, -1,  2, -2, -10, -5,  11,  2, -6, 1,  5, 0,  3,  0},
};

static uint32_t M[H]; // the figure

static int isq(int v) { // integer square root
    int r = 0;
    for (int b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= v) r += b;
    return r;
}
static void mset(int r, int c) { if (r >= 0 && r < H && c >= 0 && c < W) M[r] |= 1u << c; }

// a limb: thick line from (x0,y0) radius r0 to (x1,y1) radius r1, all Q4
static void limb(int x0, int y0, int r0, int x1, int y1, int r1) {
    int rm = r0 > r1 ? r0 : r1, vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
    int xa = (x0 < x1 ? x0 : x1) - rm, xb = (x0 > x1 ? x0 : x1) + rm, ya = (y0 < y1 ? y0 : y1) - rm, yb = (y0 > y1 ? y0 : y1) + rm;
    for (int r = ya >> 4; r <= yb >> 4; r++)
        for (int c = xa >> 4; c <= xb >> 4; c++) {
            int px_ = c * Q + 8 - x0, py = r * Q + 8 - y0, t = l2 ? (px_ * vx + py * vy) * 64 / l2 : 0;
            t = t < 0 ? 0 : t > 64 ? 64 : t;
            int dx = px_ - vx * t / 64, dy = py - vy * t / 64, rad = r0 + (r1 - r0) * t / 64;
            if (dx * dx + dy * dy <= rad * rad) mset(r, c);
        }
}

// shoulder -> elbow -> hand; the elbow bends by itself (side -1 = left, 1 = right)
static void arm(int sx, int sy, int hx, int hy, int side) {
    enum { SEG = 12 * Q };
    int dx = hx - sx, dy = hy - sy, d = isq(dx * dx + dy * dy);
    if (d > 2 * SEG - 4) dx = dx * (2 * SEG - 4) / d, dy = dy * (2 * SEG - 4) / d, d = 2 * SEG - 4, hx = sx + dx, hy = sy + dy;
    if (d < 16) d = 16;
    // elbows hang down and out; where that would flip, the bend points at you instead (no popping)
    int h = isq(SEG * SEG - d * d / 4), g = (-dy * side * 120 / 256 + dx) * 700 / d;
    h = h * (g > 256 ? 256 : g < -256 ? -256 : g) / 256;
    int nx = -dy * h / d, ny = dx * h / d;
    int ex = sx + dx / 2 + nx, ey = sy + dy / 2 + ny;
    limb(sx, sy, 27, ex, ey, 21);
    limb(ex, ey, 21, hx, hy, 15);
    limb(hx, hy, 20, hx + (hx - ex) / 10, hy + (hy - ey) / 10, 16); // the hand
}

static void leg(int hx, int hy, int fx, int fy, int knee, int side) {
    int ay = fy - 5 * Q, kx = (hx + fx) / 2 + knee, ky = (hy + ay) / 2;
    limb(hx, hy, 50, kx, ky, 32);
    limb(kx, ky, 32, (kx + fx) / 2 + side * 6, (ky * 2 + ay) / 3, 31); // calf
    limb((kx + fx) / 2 + side * 6, (ky * 2 + ay) / 3, 31, fx, ay, 17);
    limb(fx, ay, 17, fx + side * 26, fy - 12, 15); // the shoe
    limb(fx - side * 8, ay, 9, fx - side * 10, fy - 8, 8); // its heel
}

#define TAIL 6
static int  tx[TAIL], ty[TAIL], ox[TAIL], oy[TAIL]; // the ponytail (Q4), and where it was
static int  hem, hemv, flare;                       // the skirt hem's swing
static int  beat8, level, spots;                    // beats in Q8, typing level 0..256, light phase
static bool ready;
static uint8_t eq[8];

static void figure(void) {
    int            b = (beat8 >> 8) & 31, f = beat8 & 255, e = ease(f);
    const pose_t  *p = &dance[b], *q = &dance[(b + 1) & 31];
#define P(m) ((p->m * 256 + (q->m - p->m) * e) / 16) // Q4
    int amp = 200 + level * 56 / 256; // looser when you're not typing
    int cosy = 256, spin = 0;
    if (b == 24 || b == 25) { // the turn: the body narrows and widens again
        int s = ease(((b - 24) * 256 + f) / 2);
        cosy = icos(s * 4), spin = isin(s * 2); // two halves of a turn
    }
    int aw = abs(cosy), wide = 140 + aw * 116 / 256; // never thinner than side-on
    int dip = (256 - abs(isin(f * 2))) * (20 + level * 22 / 256) / 256; // down on the beat, up between
    int cx = 16 * Q, hx = cx + P(hip) * amp / 256, hy = 71 * Q + dip;
    int sx = cx + P(chest) * amp / 256, sy = hy - 23 * Q + dip / 3;
    int nx = cx + P(head) * amp / 256 + (sx - cx) / 2, ny = sy - 10 * Q + dip / 4;
    int ht = P(hipt) * cosy / 256, st = P(sht) * cosy / 256;

    // legs
    leg(hx - 44 * wide / 256, hy + 2 * Q - ht / 2, cx + P(lf) * wide / 256, FLOOR * Q - P(lfy), P(lk), -1);
    leg(hx + 44 * wide / 256, hy + 2 * Q + ht / 2, cx + P(rf) * wide / 256, FLOOR * Q - P(rfy), P(rk), 1);

    // the skirt hem swings after the hips and flies out in the turn
    hemv += ((hx - hem) * 90 - hemv * 80) / 256, hem += hemv;
    flare += (abs(spin) * 80 / 256 + abs(hemv) / 2 - flare) / 2;

    // dress: a half-width for each height, along a line that curves chest -> waist -> hips -> hem
    static const uint8_t prof[][2] = {{0, 74}, {4, 80}, {8, 72}, {14, 50}, {18, 64}, {23, 90}, {27, 100}, {35, 124}}; // px down, Q4
    int top = sy >> 4, hipd = (hy - sy) >> 4, len = hipd + 12;
    for (int i = 0; i <= len; i++) {
        int d = i <= hipd ? i * 23 / hipd : 23 + i - hipd, k = 0;
        while (k < 6 && d > prof[k + 1][0]) k++;
        int w = prof[k][1] + (prof[k + 1][1] - prof[k][1]) * (d - prof[k][0]) / (prof[k + 1][0] - prof[k][0]);
        w = w * wide / 256;
        int x, tilt;
        if (i <= hipd) {
            int u = ease(i * 256 / hipd);
            x = sx + (hx - sx) * u / 256, tilt = st + (ht - st) * u / 256;
        } else {
            int u = (i - hipd) * 256 / 12;
            x = hx + (hem - hx) * u / 256, tilt = ht, w += flare * u / 256;
        }
        for (int c = (x - w) >> 4; c <= (x + w) >> 4; c++) {
            int o = c * Q + 8 - x;
            if (abs(o) <= w) mset(top + i + ((o * tilt / 96 + 8) >> 4), c);
        }
        for (int c = (x - w) >> 4; c <= (x + w) >> 4; c++) { // no pinholes where the tilt steps
            int o = c * Q + 8 - x;
            if (abs(o) <= w && i < len) mset(top + i + 1 + ((o * tilt / 96 + 8) >> 4), c);
        }
    }

    // neck, head, and a high ponytail
    limb(sx, sy, 26, nx, ny + 3 * Q, 22);
    limb(nx, ny - 14, 66, nx, ny + 18, 50);
    int side = cosy >= 0 ? 1 : -1, rx = nx - side * (30 + 44 * aw / 256), ry = ny - 50;
    limb(nx, ny - 30, 40, rx, ry, 18); // the hair tie
    if (!ready)
        for (int i = 0; i < TAIL; i++) tx[i] = ox[i] = rx - i * 8, ty[i] = oy[i] = ry + i * 48;
    tx[0] = rx, ty[0] = ry;
    for (int i = 1; i < TAIL; i++) { // each bead keeps its speed, falls, and stays on its string
        int vx = (tx[i] - ox[i]) * 220 / 256 - side * 5 - isin(beat8 * 2) * (5 + level * 6 / 256) / 256 - spin * 30 / 256, vy = (ty[i] - oy[i]) * 200 / 256 + 21;
        ox[i] = tx[i], oy[i] = ty[i], tx[i] += vx, ty[i] += vy;
    }
    for (int n = 0; n < 4; n++)
        for (int i = 1; i < TAIL; i++) {
            int dx = tx[i] - tx[i - 1], dy = ty[i] - ty[i - 1], d = isq(dx * dx + dy * dy), L = 56;
            if (d > L) tx[i] = tx[i - 1] + dx * L / d, ty[i] = ty[i - 1] + dy * L / d;
        }
    for (int i = 1; i < TAIL; i++) limb(tx[i - 1], ty[i - 1], i == 1 ? 18 : 29 - i, tx[i], ty[i], i == TAIL - 1 ? 9 : 28 - i);

    // arms last
    arm(sx - 68 * wide / 256, sy + 20 - st / 2, sx + P(lx) * wide / 256, sy + P(ly), -1);
    arm(sx + 68 * wide / 256, sy + 20 + st / 2, sx + P(rx) * wide / 256, sy + P(ry), 1);
    ready = true;
}

static void ball(void) { // the mirror ball: facets slide round it, a few catching the light
    for (int r = 0; r < 3; r++) px(r, 16), px(r, 15);
    for (int r = 0; r < 13; r++)
        for (int c = 0; c < 13; c++) {
            int y = r * 2 - 12, x = c * 2 - 12, d = x * x + y * y;
            if (d > 156) continue;
            unpx(r + 3, c + 10);
            int hw = isq(156 - y * y), u = x * 24 / (hw + 1); // -24..24 across the row
            int lon = (u * (40 + u * u / 40)) / 24 + spots / 8; // squeezes the facets towards the edges
            bool grout = (r % 3 == 0) || ((lon & 15) < 4);
            bool lit = hash((uint32_t)((lon >> 4) * 31 + r / 3 * 7)) % 6 < 5;
            if (d > 116 || (!grout && lit)) px(r + 3, c + 10);
        }
}

static void scene(const in_t *in) {
    static uint32_t keep[H];
    if (in->rest && ready) { memcpy(cv, keep, sizeof keep); return; } // hold the pose
    if (in->t == 0) ready = false, beat8 = 0, level = 0, hem = 16 * Q, hemv = flare = 0;

    level += ((in->wpm > 90 ? 256 : in->wpm * 256 / 90) - level) / 8;
    int before = beat8 >> 8;
    beat8 += 18 + level * 10 / 256; // 84 beats a minute on her own, 130 when you're flying
    spots += 10 + level * 14 / 256;
    bool hit = (beat8 >> 8) != before;

    memset(M, 0, sizeof M);
    figure();

    // the light: specks from the ball drifting round the room
    int bar = beat8 >> 8, phrase = (bar >> 3) & 3;
    for (int i = 0; i < 26; i++) {
        uint32_t h = hash(i * 77 + 5);
        int a = (int)(h & 1023) + spots * (i & 1 ? 2 : 3) / 8, r = 20 + (int)(h >> 10) % 92;
        if (icos(a) < 40) continue; // round the back
        int c = 16 + isin(a) * 18 / 256;
        px(r, c);
        if (icos(a) > 150) px(r, c + 1), px(r + 1, c), px(r + 1, c + 1);
    }

    // the flip: the wall lights up, from the ball down, for the hands-up phrase
    int in8 = (bar & 7) * 256 + (beat8 & 255), rad = 0;
    if (phrase == 1) rad = in8 < 256 ? in8 / 2 + 8 : in8 > 7 * 256 ? (2048 - in8) / 2 : 200;
    int pulse = 9 + (255 - (beat8 & 255)) * 5 / 256;
    for (int r = 0; r < H; r++) {
        uint32_t m = M[r], halo = m | m << 1 | m >> 1;
        if (r) halo |= M[r - 1];
        if (r < H - 1) halo |= M[r + 1];
        if (r < rad && r < FLOOR + 1) cv[r] = (cv[r] | dither_mask(r, pulse)) & ~m;
        else cv[r] = (cv[r] & ~halo) | m;
    }
    ball();

    // the floor: level bars jumping on the beat and with your keys
    for (int i = 0; i < 8; i++) {
        int k = (int)(hash((uint32_t)(bar * 8 + i)) % 5);
        if (hit && eq[i] < (3 + k) * 16) eq[i] = (uint8_t)((3 + k) * 16);
        if (in->nkeys && hash(in->t + (uint32_t)i) % 3 == 0) eq[i] = 8 * 16 + 15;
        eq[i] = eq[i] > 30 ? eq[i] - 12 : 21;
        for (int r = 0; r < eq[i] >> 4; r++) cv[127 - r] |= 7u << (i * 4);
    }
    memcpy(keep, cv, sizeof keep);
}
