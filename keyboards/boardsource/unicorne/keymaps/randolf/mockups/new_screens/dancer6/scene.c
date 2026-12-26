// dancer6: a K-pop style solo in a bodysuit under a crescent moon, mist at her feet.
// Snap and glide: each move arrives quickly, then keeps drifting through the hold. She has a real
// facing (yaw), so she turns side-on for the body rolls and all the way round in the spin. Her hair
// is separate locks rooted round the back of her head in 3D: they lag behind a turn, whip round and
// fall across her back. Whole-number maths; Q4 = 1/16 px, hair in Q8.
#define Q 16
#define KEYS 24
#define HAIR 9
#define LOCKS 6
#define DUST 40

typedef struct { int16_t ls, le, rs, re, tilt, dip, knee, yaw, roll, at; } pose_t;
// arm angles, 1024 = a turn: s = upper arm (0 down, 256 out, 512 up), e = the elbow's bend from there;
// dip = how far she sinks, knee = where the knees point (Q4); yaw = which way she faces (0 = us,
// 256 = side-on); roll = size of the wave running down her body; at = where she stands on the floor, px (she steps there, the camera follows)
static const pose_t dance[KEYS] = {
    {128, -235, 470,   40, -20,   0,    0,    0,  0,   0}, // hand on the hip, the other arm high
    {132, -240, 412,  335, -44,  40,   30,    0,  0,   0}, // fingers into her hair at the crown
    {120, -200, 345,  425, -60,  16,    0,    0,  0, -10}, // combing down through it, head tipping away
    {404,  345, 404,  345,  10,   0,    0,    0,  0, -10}, // both hands in
    {412,  340, 412,  340,  36, 176, -112,    0,  0, -10}, // and down: knees together, to the left
    {400,  350, 396,  355, -36, 160,  104,    0,  0, -10}, // still low, knees swing across
    {330,  430, 330,  430,   0,  10,    0,    0,  0,   0}, // up, both hands drawing down through the hair
    { 70,   10, 300,  190,   0,  20,    0,  120,  20,  11}, // turning, one hand rising
    { 44,   30, 408,  330, -16,  30,    0,  178, 72,  16}, // the body roll: hand behind her head, held
    { 40,   34, 412,  326,  -8,  30,    0,  180, 72,  16}, // through four slow beats, only the wave moves
    { 44,   30, 408,  330, -16,  30,    0,  178, 60,  16},
    { 60,  -40, 440,   60, -30, 176,  112,   10,  0,  16}, // front: drop, hand to the thigh, other arm up
    {128, -235, 128, -235,   0,   0,    0,    0,  0,   5}, // up, both hands on her hips
    {300,  190,  70,   10,   0,  20,    0, -120, 20,  -7}, // round to the other side
    {408,  330,  44,   30,  16,  30,    0, -178, 72, -12}, // roll
    {412,  326,  40,   34,   8,  30,    0, -180, 72, -12},
    {408,  330,  44,   30,  16,  30,    0, -178, 60, -12},
    {410,  338, 130, -235,  46,  40,  -40,    0,  0,  -2}, // front: the other hand to her hair
    {340,  425, 134, -240,  62,  10,    0,    0,  0,   9}, // combing down
    {128, -235, 470,   40, -30,  60,   60,    0,  0,  20}, // hip pop, arm up
    {440,   60, 440,   60, -10,  40,    0,  -60,  0,  14}, // arms up, winding up
    {450,   80, 450,   80,   0,   0,    0,  512,  0,   3}, // the spin
    {290,  120, 130, -235, -50, 150,  -90, 1024,  0,   0}, // round to the front, landing in a half dip
    {110,  -40, 300,  160, -10,  10,    0, 1024,  0,   0},
};

static uint32_t B[H], A[H], L[H], F[H]; // body, arms, hair behind her, hair in front
static int  T, level;                   // time in moves (Q12), typing 0..256
static int  hq[LOCKS][HAIR][3], ho[LOCKS][HAIR][3]; // hair beads x, y, depth (+ = towards us) and where they were
static int  cam, camd, body, foot[2], lift[2]; // camera, her body and feet on the floor (Q4)
static int  tipo[2][2], headx, heady, chin;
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
    u = (u * 90 + ease(q > 256 ? 256 : q) * 166) / 256; // snap, then glide
    for (int i = 0; i < 4; i++) {
        int n = k + i - 1;
        v[i] = ((const int16_t *)&dance[n % KEYS])[field];
        if (field == 7) v[i] += n / KEYS % 4 * 1024; // a full turn is gained every time through
    }
    if (field == 7) for (int i = 1; i < 4; i++) while (v[i] < v[i - 1] - 1500) v[i] += 4096;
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


static void arm(int i, int sx, int sy, int cosy, int siny, int *tipx, int *tipy) {
    int side = i ? 1 : -1, s = key(i * 2, T - 300), e = key(i * 2 + 1, T - 600);
    int fa = s + e, bend = key(i * 2, T - 700) + key(i * 2 + 1, T - 1100) - fa; // the wrist trails the forearm a little
    bend = bend > 90 ? 90 : bend < -90 ? -90 : bend;
    int ax = side * cosy + siny * 5 / 8; // side-on, the arms reach forwards
    int ex = sx + isin(s) * 12 * ax / 4096, ey = sy + icos(s) * 12 / 16;
    int wx = ex + isin(fa) * 10 * ax / 4096, wy = ey + icos(fa) * 10 / 16;
    limb(A, sx, sy, 27, ex, ey, 21); // upper arm
    limb(A, ex, ey, 22, (ex + wx * 2) / 3, (ey + wy * 2) / 3, 18); // forearm, narrowing to the wrist
    limb(A, (ex + wx * 2) / 3, (ey + wy * 2) / 3, 18, wx, wy, 11);
    // the hand: one long tapered shape, bending a little at the knuckles (fingers don't survive at 5 px)
    int dx = isin(fa + bend) * ax / 256, dy = icos(fa + bend), d = isq(dx * dx + dy * dy);
    if (d < 90) dx = wx - ex, dy = wy - ey, d = isq(dx * dx + dy * dy) + 1;
    dx = dx * 64 / d, dy = dy * 64 / d; // unit = 64
    int fx = wx - ex, fy = wy - ey, fd = isq(fx * fx + fy * fy) + 1; // it leaves the wrist along the forearm
    fx = (fx * 64 / fd + dx) / 2, fy = (fy * 64 / fd + dy) / 2;
    int mx = wx + fx * 44 / 64, my = wy + fy * 44 / 64;
    limb(A, wx, wy, 13, mx, my, 18);
    limb(A, mx, my, 18, mx + dx * 56 / 64, my + dy * 56 / 64, 8);
    *tipx = mx + dx * 40 / 64, *tipy = my + dy * 40 / 64;
}

// Steps: the foot on the side she's heading for goes first, the other closes behind it, and her
// weight travels between them. Planted feet stay put on the floor; the camera eases after her.
static void walk(void) {
    int k = (T >> 12) % KEYS, u = (T & 4095) >> 4, a = dance[k].at * Q, d = dance[(k + 1) % KEYS].at * Q - a, w = u * 5 / 4;
    body = a + d * ease(w > 256 ? 256 : w) / 256;
    for (int i = 0; i < 2; i++) {
        int f = (u - ((i == 1) == (d > 0) ? 0 : 110)) * 256 / 130;
        f = f < 0 ? 0 : f > 256 ? 256 : f;
        foot[i] = a + d * ease(f) / 256, lift[i] = d ? isin(f * 2) * 44 / 256 : 0;
    }
    int was = cam;
    cam = ready ? cam + (body - cam) * 5 / 16 : body;
    camd = cam - was;
    for (int i = 0; i < 2; i++) tipo[i][0] -= camd; // what hangs in the air stays where it was as the view slides
    headx -= camd * 16;
    for (int s = 0; s < LOCKS; s++)
        for (int i = 0; i < HAIR; i++) hq[s][i][0] -= camd * 16, ho[s][i][0] -= camd * 16;
}

enum { THIGH = 20 * Q + 4, SHIN = 19 * Q + 8, REACH = THIGH + SHIN - 6 };

// A leg with real bones: thigh and shin keep their length and hinge at the knee, which points along
// `aim` (1024 = a turn, 0 = towards us) in 3D, so a knee coming at us foreshortens instead of bowing out.
static void leg(int x0, int y0, int x1, int y1, int aim, int toe) {
    int dx = x1 - x0, dy = y1 - y0, d = isq(dx * dx + dy * dy);
    if (d > REACH) dx = dx * REACH / d, dy = dy * REACH / d, d = REACH, x1 = x0 + dx, y1 = y0 + dy; // out of reach: the heel comes up
    int a = (d * d + THIGH * THIGH - SHIN * SHIN) / (2 * d), h = isq(THIGH * THIGH - a * a);
    int ux = dx * 256 / d, uy = dy * 256 / d, sx = isin(aim), dot = sx * ux / 256;
    int bx = sx - dot * ux / 256, by = -dot * uy / 256, bz = icos(aim), n = isq(bx * bx + by * by + bz * bz) + 1; // square to the leg
    bx = bx * 256 / n, by = by * 256 / n;
    int kx = x0 + ux * a / 256 + bx * h / 256, ky = y0 + uy * a / 256 + by * h / 256;
    limb(B, x0, y0, 43, (x0 + kx) / 2, (y0 + ky) / 2, 36);
    limb(B, (x0 + kx) / 2, (y0 + ky) / 2, 36, kx, ky, 25);
    int cx = kx + (x1 - kx) * 5 / 16 - bx * 9 / 256, cy = ky + (y1 - ky) * 5 / 16 - by * 9 / 256; // the calf sits behind the bone
    limb(B, kx, ky, 25, cx, cy, 27);
    limb(B, cx, cy, 27, (cx + x1 * 2) / 3, (cy + y1 * 2) / 3, 17);
    limb(B, (cx + x1 * 2) / 3, (cy + y1 * 2) / 3, 17, x1, y1, 13);
    int fx = isin(toe) * 58 / 256; // foot in a heel
    limb(B, x1, y1, 14, x1 + fx, y1 + 3 * Q + 8, 12);
    limb(B, x1 - fx / 8, y1, 8, x1 - fx / 5, y1 + 3 * Q + 8, 7);
}

static void figure(int tip[2][2]) {
    int ph = T / 8, amp = 210 + level * 60 / 256; // hips: one sway to each side per two moves
    int yaw = key(7, T), cosy = icos(yaw), siny = isin(yaw), ac = abs(cosy), as = abs(siny), cx = 16 * Q + body - cam;
    int dip = key(5, T), turn = key(6, T - 150), knee = turn * cosy / 256, roll = key(8, T);
    if (dip < 0) dip = 0;
    if (roll < 0) roll = 0;
    // the sway, later and later up the body
    int hip = isin(ph) * 54 / 256 * amp / 256, rib = -isin(ph - 110) * 34 / 256 * amp / 256, sho = -isin(ph - 190) * 22 / 256 * amp / 256, hd = isin(ph - 330) * 24 / 256 * amp / 256;
    hip = hip * cosy / 256 - knee / 3 - dip * siny / 700, rib = rib * cosy / 256, sho = sho * cosy / 256, hd = hd * cosy / 256 - knee / 6;
    // the body roll: one long wave over two moves, head -> chest -> waist -> hips -> knees. The
    // sideways sway fades out under it and the feet stay planted, so the wave is all you see
    int calm = 256 - (roll > 64 ? 64 : roll) * 7 / 2;
    hip = hip * calm / 256, rib = rib * calm / 256, sho = sho * calm / 256, hd = hd * calm / 256;
#define WAVE(lag, size) (isin(ph - (lag)) * roll * (size) / 65536 * siny / 256)
    hd += WAVE(0, 250), sho += WAVE(70, 210);
    rib += WAVE(140, 250);
    int belly = WAVE(270, 90);
    hip += WAVE(370, 220);
    sho += dip * siny / 1500;
    int rise = isin(ph * 2 + 128) * 14 / 256 * calm / 256 + dip + (256 - icos(ph - 230)) * roll / 640, breath = isin(ph * 2 - 200) * 5 / 256;
    int wide = 0; // a wide step lowers the hips: legs don't stretch
    for (int i = 0; i < 2; i++) {
        int dx = abs(foot[i] - body) + 24;
        dx = 38 * Q - isq(38 * 38 * Q * Q - dx * dx);
        if (dx > wide) wide = dx;
    }
    rise += wide * 3 / 4;
    int ht = -isin(ph) * 34 / 256 * cosy / 256, st = isin(ph - 170) * 34 / 256 * cosy / 256;

    // torso: centre line, half-width (front view / side view) and slant at a few heights, on smooth curves
    enum { N = 7 };
    static const uint8_t wf[N] = {60, 74, 60, 42, 76, 90, 72}, ws[N] = {34, 50, 48, 38, 52, 58, 44};
    int sy = 47 * Q + rise - breath;
    int ny_[N] = {sy - 10, sy + 5 * Q, sy + 11 * Q, sy + 17 * Q, 71 * Q + rise, 77 * Q + rise, 81 * Q + rise};
    int nx_[N] = {cx + sho, cx + sho * 2 / 3 + rib / 3 + siny * 6 / 256, cx + rib, cx + (rib + hip) / 2 + belly, cx + hip, cx + hip - siny * 8 / 256, cx + hip};
    int nt[N] = {st, st, st / 2, 0, ht, ht, ht / 2}, nw[N];
    for (int i = 0; i < N; i++) nw[i] = isq((wf[i] * ac / 16) * (wf[i] * ac / 16) + (ws[i] * as / 16) * (ws[i] * as / 16)) / 16;
    for (int s = 0; s < N - 1; s++) {
        int a = s ? s - 1 : 0, d = s + 2 < N ? s + 2 : N - 1, n = (ny_[s + 1] - ny_[s]) / 8 + 1;
        for (int i = 0; i <= n; i++) { // half-pixel steps, so the slant leaves no holes
            int u = i * 256 / n, y = ny_[s] + (ny_[s + 1] - ny_[s]) * u / 256;
            int x = curve(nx_[a], nx_[s], nx_[s + 1], nx_[d], u), w = curve(nw[a], nw[s], nw[s + 1], nw[d], u), t = nt[s] + (nt[s + 1] - nt[s]) * u / 256;
            for (int c = (x - w) >> 4; c <= (x + w) >> 4; c++) {
                int m = c * Q + 8, r = (y + (m - x) * t / 90) >> 4;
                if (m >= x - w && m <= x + w && c >= 0 && c < W && r >= 0 && r < H) B[r] |= 1u << c;
            }
        }
    }

    // legs: the weight sits on one; the other relaxes, heel up, knee turning in. In a dip both bend
    for (int i = 0; i < 2; i++) {
        int side = i ? 1 : -1, face = cosy < 0 ? -1 : 1, free_ = (128 - side * isin(ph - 40) / 2 * calm / 256) * (256 - dip) / 256;
        int x0 = cx + hip + side * 45 * cosy / 256 + side * as * 10 / 256 * face, y0 = 79 * Q + rise + side * ht / 2;
        int fx = 16 * Q + foot[i] - cam + side * (46 + free_ * 26 / 256) * cosy / 256 + side * as * 58 / 256 * face;
        int fy = 118 * Q - lift[i] - free_ * 40 / 256 - dip / 9;
        leg(x0, y0, fx, fy, yaw + turn * 3 / 2 - side * free_ * 70 / 256, yaw + turn / 2 + side * 80);
    }

    // neck and head: chin up, tipping lazily
    int tl = key(4, T - 700) * cosy / 256 + isin(ph - 420) * 14 / 256 * cosy / 256, nx = cx + sho + hd / 4, hx = cx + sho + hd / 2 + tl / 2 + siny * 14 / 256, hy = sy - 8 * Q - 10 - breath;
    limb(B, cx + sho, sy + 4, 30, nx + tl / 5, sy - 5 * Q, 23);
    limb(B, hx + tl / 3, hy - 22, 66, hx - tl / 4 + siny * 16 / 256, hy + 34, 38);
    chin = (hy + 70) >> 4;

    for (int i = 0; i < 2; i++) {
        int side = i ? 1 : -1;
        arm(i, cx + sho + side * 58 * cosy / 256, sy + 10 + side * st / 2, cosy, siny, &tip[i][0], &tip[i][1]);
    }

    // hair: every lock is rooted at its own place round the back of her head and hangs in 3D
    int hcx = (hx + tl / 3) * 16, hcy = (hy - 42) * 16, mvx = ready ? (hcx - headx) * 5 / 8 : 0, mvy = ready ? (hcy - heady) * 7 / 8 : 0;
    headx = hcx, heady = hcy;
    for (int s = 0; s < LOCKS; s++) {
        static const int16_t at[LOCKS] = {-300, -180, -60, 60, 180, 300}; // round from the back of the head
        int az = yaw + 512 + at[s], ox = isin(az), oz = icos(az), S = 3 * 256 - abs(at[s]) / 4;
        int rx = hcx + ox * 48 * 16 / 256, rz = oz * 48 * 16 / 256, ry = hcy + abs(at[s]) / 2;
        int (*X)[3] = hq[s], (*P)[3] = ho[s];
        if (!ready)
            for (int i = 0; i < HAIR; i++) X[i][0] = P[i][0] = rx + ox * i / 3, X[i][1] = P[i][1] = ry + i * S, X[i][2] = P[i][2] = rz + oz * i / 3;
        for (int i = 1; i < HAIR; i++) { // most of the head's travel carries straight over; its turning doesn't
            X[i][0] += mvx, P[i][0] += mvx, X[i][1] += mvy, P[i][1] += mvy;
            int v[3];
            for (int k = 0; k < 3; k++) v[k] = (X[i][k] - P[i][k]) * (k == 1 ? 200 : 206) / 256, P[i][k] = X[i][k];
            X[i][0] += v[0] + isin(T / 16 - i * 90 + s * 60) * 8 / 256, X[i][1] += v[1] + 80, X[i][2] += v[2];
            for (int h = 0; h < 2; h++) { // combed: drawn out to the side with the fingers
                int dx = X[i][0] - tip[h][0] * 16, dy = X[i][1] - tip[h][1] * 16, mx = (tip[h][0] - tipo[h][0]) * 16, my = (tip[h][1] - tipo[h][1]) * 16;
                if (!ready || i < 3 || dx * dx + dy * dy > 1100 * 1100) continue;
                mx = mx > 300 ? 300 : mx < -300 ? -300 : mx, my = my > 200 ? 200 : my < -60 ? -60 : my;
                X[i][0] += mx / 3 + (dx > 0 ? 50 : -50), X[i][1] += my / 3;
            }
        }
        X[0][0] = rx, X[0][1] = ry, X[0][2] = rz;
        for (int n = 0; n < 5; n++)
            for (int i = 1; i < HAIR; i++) {
                int dx = X[i][0] - X[i - 1][0], dy = X[i][1] - X[i - 1][1], dz = X[i][2] - X[i - 1][2], d = isq(dx * dx + dy * dy + dz * dz);
                if (d > S) X[i][0] = X[i - 1][0] + dx * S / d, X[i][1] = X[i - 1][1] + dy * S / d, X[i][2] = X[i - 1][2] + dz * S / d;
                if (X[i][1] < ry + i * (250 + i * 26)) X[i][1] = ry + i * (250 + i * 26); // it has weight: it swings out, never up
                int bx = X[i][0] - (cx + sho) * 16, bz = X[i][2], br = isq(bx * bx + bz * bz), min = i < 3 ? 900 : i < 5 ? 1000 : 1150;
                if (br < min) { // it lies on her neck and shoulders, not inside them
                    if (br < 60) bx = ox, bz = oz, br = 256;
                    X[i][0] = (cx + sho) * 16 + bx * min / br, X[i][2] = bz * min / br;
                }
            }
        for (int i = 1; i < HAIR; i++)
            limb(X[i][2] + X[i - 1][2] > 700 ? F : L, X[i - 1][0] / 16, X[i - 1][1] / 16, i == 1 ? 32 : 31 - i * 2, X[i][0] / 16, X[i][1] / 16, i == HAIR - 1 ? 8 : 29 - i * 2);
    }
    memcpy(tipo, tip, sizeof tipo);
    ready = true;
}

// what slides past as she travels: stars at two depths, and low hills on the horizon
static uint32_t far(int r) {
    uint32_t m = 0;
    for (int c = 0; c < W; c++) {
        int x = c * Q + 4096 * Q, s1 = (x + cam / 5) / Q, s2 = (x + cam / 2) / Q, g = x + cam * 2 / 3;
        if (r > 2 && r < 90 && hash((uint32_t)(s1 * 131 + r)) % 230 == 0) m |= 1u << c;
        if (r > 24 && r < 100 && hash((uint32_t)(s2 * 193 + r + 7000)) % 300 == 0) m |= 1u << c;
        int top = 109 - isin(g * 20 / Q) * 4 / 256 - isin(g * 47 / Q + 300) * 2 / 256;
        if (r == top || (r > top && bayer(c + cam * 2 / 3 / Q, r) < 2)) m |= 1u << c;
    }
    return m;
}

static void scene(const in_t *in) {
    static uint32_t keep[H];
    static uint32_t seed;
    if (in->rest && ready) { memcpy(cv, keep, sizeof keep); return; } // hold the pose
    if (in->t == 0) ready = false, T = 0, level = 0, cam = 0, seed = 1, memset(dust, 0, sizeof dust);
    level += ((in->wpm > 90 ? 256 : in->wpm * 256 / 90) - level) / 16;
    T += 240 + level * 100 / 256; // two beats a move: about 140 bpm on her own, 200 when you're flying
    if (T >= KEYS * 4096 * 16) T -= KEYS * 4096 * 16;

    memset(B, 0, sizeof B), memset(A, 0, sizeof A), memset(L, 0, sizeof L), memset(F, 0, sizeof F);
    int tip[2][2];
    walk();
    figure(tip);

    // a crescent moon she reaches for, drifting across above her
    int mx = 16 * Q - cam / 12 + isin(T / 64) * 7 / 16, mr = 11 * Q + isin(T / 32) * 24 / 256, rad = 7 * Q + 8;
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
            dust[i].x += dust[i].vx - camd * 16, dust[i].y += dust[i].vy;
        }
    }

    for (int r = 0; r < H; r++) {
        uint32_t a = A[r], n = (r ? A[r - 1] : 0) | (r < H - 1 ? A[r + 1] : 0) | a << 1 | a >> 1 | a;
        uint32_t fr = F[r] & ~n, rim = (F[r] << 1 | F[r] >> 1 | (r < H - 1 ? F[r + 1] : 0) | (r ? F[r - 1] : 0)) & ~F[r];
        if (r <= chin || icos(key(7, T)) > -40) rim = 0; // only with her back to us: hair in front of her: a dark edge where it falls across her body
        uint32_t f = (B[r] & ~rim) | A[r] | fr | (L[r] & ~n); // a thin gap keeps an arm clear of the hair
        uint32_t h = f | f << 1 | f >> 1 | (r ? A[r - 1] : 0) | (r < H - 1 ? A[r + 1] : 0);
        cv[r] = f | ((moon[r] | far(r)) & ~(h | h << 1 | h >> 1));
    }
    for (int i = 0; i < DUST; i++) {
        int c = dust[i].x >> 8, r = dust[i].y >> 8;
        if (dust[i].life <= 0 || r < 0 || r >= H || c < 0 || c >= W) continue;
        if (dust[i].life < 14 && (hash((uint32_t)(i * 97 + dust[i].life / 2)) & 1)) continue; // twinkles out
        if (((B[r] | A[r] | L[r] | F[r]) >> c & 1) == 0) cv[r] |= 1u << c;
    }
    // mist round her feet
    for (int r = 100; r < H; r++)
        for (int c = 0; c < W; c++) {
            int g = c * Q + cam; // the mist lies on the floor
            int v = isin(g * 22 / Q + T / 8) + isin(g * 41 / Q - T / 8 + r * 20) + isin(r * 30 - T / 16 + g * 9 / Q);
            int lv = (r - 117) * 11 / 10 + v * 5 / 768 + level / 128;
            if (bayer(c, r) < lv) cv[r] |= 1u << c;
        }
    memcpy(keep, cv, sizeof keep);
}
