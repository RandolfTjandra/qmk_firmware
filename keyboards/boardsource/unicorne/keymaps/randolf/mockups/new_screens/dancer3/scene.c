// dancer3: a K-pop style solo under a crescent moon, mist at her feet. The rhythm is snap and glide:
// each move arrives quickly, then keeps drifting through the hold, so she never stops dead.
// Hips lead and ribs, shoulders and head follow; arms swing by angle along smooth curves; loose
// hair hangs in separate locks that her fingers comb through and lift; the knees bend together to
// one side for the dips. Whole-number maths; Q4 = 1/16 px.
#define Q 16
#define KEYS 16
#define HAIR 9
#define LOCKS 5
#define DUST 40

typedef struct { int16_t ls, le, rs, re, tilt, dip, knee; } pose_t;
// arm angles, 1024 = a turn: s = upper arm (0 down, 256 out, 512 up), e = the elbow's bend from there;
// dip = how far she sinks, knee = where the knees point while she does (both Q4)
static const pose_t dance[KEYS] = {
    {128, -235, 480,   60, -20,   0,    0}, // hand on the hip, the other arm high
    {132, -240, 412,  335, -44,  40,   30}, // fingers into her hair at the crown
    {120, -200, 345,  425, -60,  16,    0}, // combing down through it, head tipping away
    {404,  345, 404,  345,  10,   0,    0}, // both hands in
    {412,  340, 412,  340,  36, 216, -112}, // and down: knees together, to the left
    {400,  350, 396,  355, -36, 200,  104}, // still low, knees swing across
    {330,  430, 330,  430,   0,  10,    0}, // up, both hands drawing down through the hair
    { 90,   60, 100,   50,  30,  30,   40}, // thrown open
    { 60,  -70, 478,   60,  44, 224,  112}, // drop again: hand to the thigh, other arm up
    {120, -200, 330,  150,  10,  20,  -20}, // roll back up
    {410,  338, 130, -235,  46,  50,  -40}, // the other hand to her hair
    {340,  425, 134, -240,  62,  10,    0}, // combing down
    {470,   95, 470,   95, -10,   0,    0}, // wrists meet overhead: the turn
    {480,   80, 480,   80,  10,   0,    0},
    {290,  120, 130, -235, -50, 150,  -90}, // lands in a half dip
    {110,  -60, 300,  200, -10,  10,    0},
};

static uint32_t B[H], A[H], L[H]; // body, arms, hair
static int  T, level;             // time in poses (Q12), typing 0..256
static int  hx_[LOCKS][HAIR], hy_[LOCKS][HAIR], ho[LOCKS][HAIR], hp[LOCKS][HAIR]; // hair beads (Q8) and where they were
static int  tipo[2][2];
static int  hem, hemv, flare;
static bool ready;
static struct { int x, y, vx, vy, life; } dust[DUST]; // Q8

static int isq(int v) {
    int r = 0;
    for (int b = 1 << 15; b; b >>= 1)
        if ((r + b) <= 46340 && (r + b) * (r + b) <= v) r += b;
    return r;
}
// a smooth curve through four values, at u (0..256) between b and c: speed carries across poses
static int curve(int a, int b, int c, int d, int u) {
    int t2 = u * u / 256, t3 = t2 * u / 256;
    return b + ((c - a) * u + (2 * a - 5 * b + 4 * c - d) * t2 + (3 * b - a - 3 * c + d) * t3) / 512;
}
static int key(int field, int t) { // a pose field at time t
    int k = (t >> 12) + KEYS * 4, u = (t & 4095) >> 4, v[4], q = u * 7 / 4;
    u = (u * 64 + ease(q > 256 ? 256 : q) * 192) / 256; // snap, then glide
    for (int i = 0; i < 4; i++) v[i] = ((const int16_t *)&dance[(k + i - 1) % KEYS])[field];
    return curve(v[0], v[1], v[2], v[3], u);
}

static void limb(uint32_t *m, int x0, int y0, int r0, int x1, int y1, int r1) { // tapered line, Q4
    int rm = r0 > r1 ? r0 : r1, vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
    int xa = (x0 < x1 ? x0 : x1) - rm, xb = (x0 > x1 ? x0 : x1) + rm, ya = (y0 < y1 ? y0 : y1) - rm, yb = (y0 > y1 ? y0 : y1) + rm;
    for (int r = ya >> 4; r <= yb >> 4; r++)
        for (int c = xa >> 4; c <= xb >> 4; c++) {
            if (r < 0 || r >= H || c < 0 || c >= W) continue;
            int qx = c * Q + 8 - x0, qy = r * Q + 8 - y0, t = l2 ? (qx * vx + qy * vy) * 64 / l2 : 0;
            t = t < 0 ? 0 : t > 64 ? 64 : t;
            int dx = qx - vx * t / 64, dy = qy - vy * t / 64, rad = r0 + (r1 - r0) * t / 64;
            if (dx * dx + dy * dy <= rad * rad) m[r] |= 1u << c;
        }
}

static void arm(int i, int sx, int sy, int cosy, int *tipx, int *tipy) {
    int side = i ? 1 : -1, s = key(i * 2, T - 500), e = key(i * 2 + 1, T - 1000); // the elbow follows the shoulder
    int fa = s + e; // and the wrist trails the forearm
    int f0 = key(i * 2, T - 900) + key(i * 2 + 1, T - 1500), wa = fa - (fa - f0) * 3 / 2;
    int x[4], y[4], ang[3] = {s, fa, wa}, len[3] = {12, 11, 5};
    x[0] = sx, y[0] = sy;
    for (int k = 0; k < 3; k++) x[k + 1] = x[k] + side * isin(ang[k]) * len[k] * cosy / 4096, y[k + 1] = y[k] + icos(ang[k]) * len[k] / 16;
    // round the joints off: a curve along the whole arm rather than sticks
    int ox = x[0], oy = y[0];
    for (int k = 1; k <= 12; k++) {
        int nx, ny;
        if (k <= 7) { // shoulder .. middle of the forearm, bending round the elbow
            int u = k * 256 / 7, v = 256 - u, mx = (x[1] + x[2]) / 2, my = (y[1] + y[2]) / 2;
            int ex = x[1] + (x[1] * 2 - x[0] - mx) / 5, ey = y[1] + (y[1] * 2 - y[0] - my) / 5;
            nx = (x[0] * (v * v / 256) + 2 * ex * (u * v / 256) + mx * (u * u / 256)) / 256;
            ny = (y[0] * (v * v / 256) + 2 * ey * (u * v / 256) + my * (u * u / 256)) / 256;
        } else { // .. fingertips, bending round the wrist
            int u = (k - 7) * 256 / 5, v = 256 - u, mx = (x[1] + x[2]) / 2, my = (y[1] + y[2]) / 2;
            nx = (mx * (v * v / 256) + 2 * x[2] * (u * v / 256) + x[3] * (u * u / 256)) / 256;
            ny = (my * (v * v / 256) + 2 * y[2] * (u * v / 256) + y[3] * (u * u / 256)) / 256;
        }
        limb(A, ox, oy, 25 - k, nx, ny, k == 12 ? 9 : 24 - k);
        ox = nx, oy = ny;
    }
    *tipx = ox, *tipy = oy;
}

static void figure(int tip[2][2]) {
    int ph = T / 8, amp = 210 + level * 60 / 256; // hips: one sway to each side per two poses
    int cosy = 256, spin = 0, k = (T >> 12) % KEYS;
    if (k == 12 || k == 13) { // a slow full turn
        int u = ease(((k - 12) * 4096 + (T & 4095)) / 32);
        cosy = icos(u * 4), spin = isin(u * 2);
    }
    int wide = 150 + abs(cosy) * 106 / 256, cx = 16 * Q;
    int dip = key(5, T), knee = key(6, T - 250);
    // the sway, later and later up the body
    int hip = isin(ph) * 66 * amp / 65536, rib = -isin(ph - 110) * 34 * amp / 65536, sho = -isin(ph - 190) * 22 * amp / 65536, hd = -knee / 6 + isin(ph - 330) * 24 * amp / 65536;
    hip -= knee / 4;
    int kn = knee / 2 + isin(ph + 90) * 34 * amp / 65536, rise = isin(ph * 2 + 128) * 14 / 256 + (dip > 0 ? dip : 0), breath = isin(ph * 2 - 200) * 5 / 256;
    int ht = -isin(ph) * 34 / 256 * cosy / 256, st = isin(ph - 170) * 34 / 256 * cosy / 256;

    hemv += ((cx + kn / 2 - hem) * 14 - hemv * 40) / 256, hem += hemv;
    flare += (abs(spin) * 70 / 256 - flare) / 5;

    // the gown: centre line, half-width and slant at a few heights, joined by smooth curves
    enum { N = 7 };
    int sy = 47 * Q + rise - breath;
    int ny_[N] = {sy - 10, sy + 5 * Q, sy + 11 * Q, sy + 17 * Q, 73 * Q + rise, 80 * Q + rise, 89 * Q + rise - dip / 5};
    int nx_[N] = {cx + sho, cx + sho * 2 / 3 + rib / 3, cx + rib, cx + (rib + hip) / 2, cx + hip, cx + hip, cx + hip * 3 / 4 + (hem - cx) / 2 - hemv};
    int nw[N] = {58, 76, 64, 46, 82, 96, 124 + flare * 2 + abs(hemv)};
    int nt[N] = {st, st, st / 2, 0, ht, ht, ht};
    for (int s = 0; s < N - 1; s++) {
        int a = s ? s - 1 : 0, d = s + 2 < N ? s + 2 : N - 1, n = (ny_[s + 1] - ny_[s]) / 8 + 1;
        for (int i = 0; i <= n; i++) { // half-pixel steps, so the slant leaves no holes
            int u = i * 256 / n, y = ny_[s] + (ny_[s + 1] - ny_[s]) * u / 256;
            int x = curve(nx_[a], nx_[s], nx_[s + 1], nx_[d], u), w = curve(nw[a], nw[s], nw[s + 1], nw[d], u) * wide / 256, t = nt[s] + (nt[s + 1] - nt[s]) * u / 256;
            int xl = x - w, xr = x + w;
            for (int c = xl >> 4; c <= xr >> 4; c++) {
                int m = c * Q + 8;
                if (m < xl || m > xr || c < 0 || c >= W) continue;
                int r = (y + (m - x) * t / 90) >> 4;
                if (r >= 0 && r < H) B[r] |= 1u << c;
            }
        }
    }

    // legs: the weight sits on one while the other relaxes; in a dip both bend and the knees go together
    for (int i = 0; i < 2; i++) {
        int side = i ? 1 : -1, free_ = (128 - side * isin(ph - 40) / 2) * (256 - (dip < 0 ? 0 : dip)) / 256; // 0 = standing on it, 256 = loose
        int x0 = cx + hip * 15 / 16 + side * 42 * wide / 256, y0 = 80 * Q + rise, fx = cx + side * (50 + free_ * 30 / 256) * cosy / 256, fy = 118 * Q - free_ * 14 / 256 - dip / 12;
        int kx = (x0 + fx) / 2 - side * (free_ * 26 / 256 - 8) + knee * (side * knee > 0 ? 9 : 11) / 10, ky = 98 * Q + rise / 2 - free_ * 10 / 256;
        int ax = x0, ay = y0, r0 = 46;
        for (int k = 1; k <= 10; k++) { // one curve hip -> knee -> ankle, fuller at thigh and calf
            static const uint8_t lr[11] = {46, 44, 40, 35, 29, 25, 27, 26, 21, 16, 14};
            int u = k * 256 / 10, x, y;
            if (u <= 128) x = curve(2 * x0 - kx, x0, kx, fx, u * 2), y = y0 + (ky - y0) * u / 128;
            else x = curve(x0, kx, fx, fx + (fx - kx) / 3, u * 2 - 256), y = ky + (fy - ky) * (u - 128) / 128;
            limb(B, ax, ay, r0, x, y, lr[k]);
            ax = x, ay = y, r0 = lr[k];
        }
        limb(B, fx, fy, 15, fx + side * 20, fy + 4 * Q, 13); // pointed shoe and its heel
        limb(B, fx - side * 4, fy, 8, fx - side * 8, fy + 4 * Q, 8);
    }

    // neck and head: chin up, tipping lazily
    int tl = key(4, T - 1400) * cosy / 256 + isin(ph - 420) * 14 / 256, nx = cx + sho + hd / 4, hx = cx + sho + hd / 2 + tl / 2, hy = sy - 11 * Q - breath;
    limb(B, cx + sho, sy + 4, 30, nx + tl / 5, sy - 6 * Q, 21);
    limb(B, hx + tl / 3, hy - 20, 55, hx - tl / 4, hy + 36, 29);

    for (int i = 0; i < 2; i++) {
        int side = i ? 1 : -1;
        arm(i, cx + sho + side * 56 * cosy / 256, sy + 10 + side * st / 2, cosy, &tip[i][0], &tip[i][1]);
    }
    // hair: loose locks from the parting down past her shoulders; fingers carry the locks they touch
    for (int s = 0; s < LOCKS; s++) {
        int o = s * 2 - (LOCKS - 1), *X = hx_[s], *Y = hy_[s], *P = ho[s], *R = hp[s]; // o: -4 .. 4 across the head
        int rx = (hx + tl / 3 + o * 9 * wide / 256) * 16, ry = (hy - 40 + o * o * 2) * 16, S = 3 * 256 - abs(o) * 12;
        if (!ready)
            for (int i = 0; i < HAIR; i++) X[i] = P[i] = rx + o * i * 20, Y[i] = R[i] = ry + i * S;
        int cxm = ready ? (rx - X[0]) * 5 / 8 : 0, cym = ready ? (ry - Y[0]) * 7 / 8 : 0; // most of the head's move carries straight over
        X[0] = rx, Y[0] = ry;
        for (int i = 1; i < HAIR; i++) X[i] += cxm, P[i] += cxm, Y[i] += cym, R[i] += cym;
        for (int i = 1; i < HAIR; i++) {
            int vx = (X[i] - P[i]) * 208 / 256 + isin(T / 16 - i * 90 + s * 60) * 9 / 256 + spin * o * 14 / 256, vy = (Y[i] - R[i]) * 200 / 256 + 60;
            P[i] = X[i], R[i] = Y[i], X[i] += vx, Y[i] += vy;
            for (int h = 0; h < 2; h++) {
                int dx = X[i] - tip[h][0] * 16, dy = Y[i] - tip[h][1] * 16, mx = (tip[h][0] - tipo[h][0]) * 16, my = (tip[h][1] - tipo[h][1]) * 16;
                if (ready && dx * dx + dy * dy < 1100 * 1100) { // combed: drawn out to the side with the fingers
                    mx = mx > 300 ? 300 : mx < -300 ? -300 : mx, my = my > 200 ? 200 : my < -60 ? -60 : my;
                    X[i] += mx / 3 + (h ? 70 : -70), Y[i] += my / 3;
                }
            }
        }
        for (int n = 0; n < 5; n++)
            for (int i = 1; i < HAIR; i++) {
                int dx = X[i] - X[i - 1], dy = Y[i] - Y[i - 1], d = isq(dx * dx + dy * dy);
                if (d > S) X[i] = X[i - 1] + dx * S / d, Y[i] = Y[i - 1] + dy * S / d;
                if (Y[i] < ry + i * 200) Y[i] = ry + i * 200; // it has weight: it swings out, never up
                int keep = (sy - 7 * Q) * 16, off = X[i] - (cx + sho) * 16; // it falls beside the neck, not through it
                if (o && Y[i] > keep && off * o < 0) X[i] -= off / 3;
                if (o && i > 2 && i < 7 && off * (o > 0 ? 1 : -1) < 1150) X[i] += (o > 0 ? 40 : -40);
            }
        for (int i = 1; i < HAIR; i++) limb(L, X[i - 1] / 16, Y[i - 1] / 16, i == 1 ? 34 : 33 - i * 2, X[i] / 16, Y[i] / 16, i == HAIR - 1 ? 8 : 31 - i * 2);
    }
    memcpy(tipo, tip, sizeof tipo);
    ready = true;
}

static void scene(const in_t *in) {
    static uint32_t keep[H];
    static uint32_t seed;
    if (in->rest && ready) { memcpy(cv, keep, sizeof keep); return; } // hold the pose
    if (in->t == 0) ready = false, T = 0, level = 0, hem = 16 * Q, hemv = flare = 0, seed = 1, memset(dust, 0, sizeof dust);
    level += ((in->wpm > 90 ? 256 : in->wpm * 256 / 90) - level) / 16;
    T += 240 + level * 100 / 256; // two beats a move: about 140 bpm on her own, 200 when you're flying
    if (T >= KEYS * 4096 * 16) T -= KEYS * 4096 * 16;

    memset(B, 0, sizeof B), memset(A, 0, sizeof A), memset(L, 0, sizeof L);
    int tip[2][2];
    figure(tip);

    // a crescent moon she reaches for, drifting across above her
    int mx = 16 * Q + isin(T / 64) * 7 / 16, mr = 11 * Q + isin(T / 32) * 24 / 256, rad = 7 * Q + 8;
    uint32_t moon[H] = {0};
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < W; c++) {
            int dx = c * Q + 8 - mx, dy = r * Q + 8 - mr, ex = dx - 58, ey = dy + 30;
            if (dx * dx + dy * dy < rad * rad && ex * ex + ey * ey >= rad * rad) moon[r] |= 1u << c;
        }

    // dust off her fingertips; every key throws a little more
    int want = ((T >> 7) % 3 == 0) + in->nkeys * 2;
    for (int i = 0; i < DUST; i++) {
        if (dust[i].life <= 0 && want > 0) {
            uint32_t h = hash(seed++);
            int k = h & 1;
            dust[i].x = tip[k][0] * 16, dust[i].y = tip[k][1] * 16, dust[i].vx = (int)(h >> 4 & 127) - 64, dust[i].vy = (int)(h >> 12 & 63) - 40, dust[i].life = 30 + (h >> 20 & 31), want--;
        }
        if (dust[i].life > 0) {
            dust[i].life--, dust[i].vx = dust[i].vx * 245 / 256 + isin(dust[i].y / 12 + T / 8) * 7 / 256, dust[i].vy = dust[i].vy * 245 / 256 + 3;
            dust[i].x += dust[i].vx, dust[i].y += dust[i].vy;
        }
    }

    for (int r = 0; r < H; r++) {
        uint32_t a = A[r], n = (r ? A[r - 1] : 0) | (r < H - 1 ? A[r + 1] : 0) | a << 1 | a >> 1 | a;
        uint32_t f = B[r] | A[r] | (L[r] & ~n); // a thin gap keeps an arm clear of the hair
        uint32_t h = f | f << 1 | f >> 1 | (r ? A[r - 1] : 0) | (r < H - 1 ? A[r + 1] : 0);
        cv[r] = f | (moon[r] & ~h);
    }
    for (int i = 0; i < DUST; i++) {
        int c = dust[i].x >> 8, r = dust[i].y >> 8;
        if (dust[i].life <= 0 || r < 0 || r >= H || c < 0 || c >= W) continue;
        if (dust[i].life < 14 && (hash((uint32_t)(i * 97 + dust[i].life / 2)) & 1)) continue; // twinkles out
        if (((B[r] | A[r] | L[r]) >> c & 1) == 0) cv[r] |= 1u << c;
    }
    // mist round her feet
    for (int r = 100; r < H; r++)
        for (int c = 0; c < W; c++) {
            int v = isin(c * 22 + T / 8) + isin(c * 41 - T / 8 + r * 20) + isin(r * 30 - T / 16 + c * 9);
            int lv = (r - 117) * 11 / 10 + v * 5 / 768 + level / 128;
            if (bayer(c, r) < lv) cv[r] |= 1u << c;
        }
    memcpy(keep, cv, sizeof keep);
}
