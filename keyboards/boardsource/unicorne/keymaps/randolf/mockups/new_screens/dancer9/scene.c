// dancer9: one dancer. Her joints come from motion.h (several clips combined by combine.py, or a dance of her own from
// choreo.py); this file draws one body over them and adds the hair, dust, night sky and a camera that follows and zooms.
// Whole-number maths only; Q4 = 1/16 px, hair in Q8.
#ifndef MOTION
#define MOTION "motion.h"
#endif
#include MOTION
#define Q 16
#define HAIR 8
#define LOCKS 6
#define DUST 28
#define FLOOR (121 * Q)

static uint32_t B[H], A[H], L[H];       // body, arms, hair
static int  T, clock_, level, laps;     // clock_ = place in the recording (Q8 frames), T = ambient time
static int  cam, camd;                  // the camera on the floor (Q4)
static int  j[JOINTS][3];               // this frame's joints on screen: x, y (down), z
static int  hq[LOCKS][HAIR][3], ho[LOCKS][HAIR][3]; // hair beads x, y, depth (+ = towards us) and where they were
static int  tipo[2][2], headx, heady, headpz;
static int  zoom = 256;                 // Q8: how close the camera is
#define EYE (46 * Q)                    // the height it zooms in on: her head and shoulders
static bool ready;
static struct { int x, y, vx, vy, life; } dust[DUST]; // Q8

static int isq(int v) {
    int r = 0;
    for (int b = 1 << 15; b; b >>= 1)
        if ((r + b) <= 46340 && (r + b) * (r + b) <= v) r += b;
    return r;
}

static void limb(uint32_t *m, int x0, int y0, int r0, int x1, int y1, int r1) { // tapered line, Q4
    x0 = 16 * Q + (x0 - 16 * Q) * zoom / 256, x1 = 16 * Q + (x1 - 16 * Q) * zoom / 256, r0 = r0 * zoom / 256;
    int eye = zoom < 256 ? FLOOR : EYE; // pulling back, her feet stay on the floor
    y0 = eye + (y0 - eye) * zoom / 256, y1 = eye + (y1 - eye) * zoom / 256, r1 = r1 * zoom / 256;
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



#define LIMB(m, p, r0, q, r1) limb(m, (p)[0], (p)[1], r0, (q)[0], (q)[1], r1)

// This moment's joints, between two recorded frames, seen by the camera.
static void read_joints(void) {
    int f = clock_ >> 8, u = clock_ & 255, g = (f + 1) % FRAMES, lo = 1 << 20, hi = -lo;
    zoom = zoom_at[f] + (zoom_at[g] - zoom_at[f]) * u / 256;
    for (int i = 0; i < JOINTS; i++)
        for (int k = 0; k < 3; k++) {
            int a = motion[f][i][k], b = motion[g][i][k] + (g < f && k == 0 && i != FACE ? TRAVEL : 0);
            j[i][k] = a + (b - a) * u / 256;
        }
    for (int i = 0; i < FACE; i++) {
        j[i][0] += laps * TRAVEL, j[i][1] = FLOOR - j[i][1];
        if (j[i][0] < lo) lo = j[i][0];
        if (j[i][0] > hi) hi = j[i][0];
    }
    int aim = (j[PEL][0] + j[HEAD][0] + lo + hi) / 4, was = cam; // framed on her, leaning towards whatever she reaches with
    cam = ready ? cam + (aim - cam) * 6 / 16 : aim;
    camd = ready ? cam - was : 0;
    for (int i = 0; i < FACE; i++) j[i][0] += 16 * Q - cam;
    for (int i = 0; i < 2; i++) tipo[i][0] -= camd; // what hangs in the air stays where it was as the view slides
    headx -= camd * 16;
    for (int s = 0; s < LOCKS; s++)
        for (int i = 0; i < HAIR; i++) hq[s][i][0] -= camd * 16, ho[s][i][0] -= camd * 16;
}

// The torso: cross-sections along the recorded spine, each as wide as a body turned that way would be.
static void torso(void) {
    enum { N = 7 };
    static const uint8_t wide[N] = {24, 66, 64, 52, 45, 74, 70}, deep[N] = {20, 34, 42, 38, 33, 48, 42};
    int p[N][2], ax[2][3];
    for (int k = 0; k < 3; k++) ax[0][k] = j[SHL][k] - j[SHR][k], ax[1][k] = j[HIL][k] - j[HIR][k];
    int n0 = isq(ax[0][0] * ax[0][0] + ax[0][1] * ax[0][1] + ax[0][2] * ax[0][2]) + 1, n1 = isq(ax[1][0] * ax[1][0] + ax[1][1] * ax[1][1] + ax[1][2] * ax[1][2]) + 1;
    for (int k = 0; k < 2; k++) {
        int sm = (j[SHL][k] + j[SHR][k]) / 2, hm = (j[HIL][k] + j[HIR][k]) / 2;
        p[0][k] = j[NECK][k], p[1][k] = (sm * 3 + j[SP3][k]) / 4, p[2][k] = (sm + j[SP3][k]) / 2;
        p[3][k] = (j[SP3][k] + j[SP2][k]) / 2, p[4][k] = (j[SP2][k] + j[SP1][k]) / 2, p[5][k] = (j[PEL][k] * 2 + hm) / 3, p[6][k] = hm + (hm - j[PEL][k]);
    }
    for (int s = 0; s < N - 1; s++)
        for (int i = 0; i <= 6; i++) {
            int u = i * 256 / 6, a = s ? s - 1 : 0, d = s + 2 < N ? s + 2 : N - 1, v = (s * 256 + u) / (N - 1), c[2], e[3];
            for (int k = 0; k < 2; k++) { // a smooth curve through the sections
                int p0 = p[a][k], p1 = p[s][k], p2 = p[s + 1][k], p3 = p[d][k];
                c[k] = p1 + ((p2 - p0) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * (u * u / 256) + (3 * p1 - p0 - 3 * p2 + p3) * (u * u / 256 * u / 256)) / 512;
            }
            for (int k = 0; k < 3; k++) e[k] = (ax[0][k] * 256 / n0 * (256 - v) + ax[1][k] * 256 / n1 * v) / 256; // across her body, chest -> hips
            int w = wide[s] + (wide[s + 1] - wide[s]) * ease(u) / 256, dp = deep[s] + (deep[s + 1] - deep[s]) * ease(u) / 256;
            int fl = isq(e[0] * e[0] + e[1] * e[1]), ez = abs(e[2]); // how much of her width faces us
            if (fl > 256) fl = 256;
            int half = isq((w * fl / 256) * (w * fl / 256) + (dp * ez / 256) * (dp * ez / 256)), r = half < 26 ? half : 26, ex = half - r;
            int ux = fl > 24 ? e[0] * 256 / fl : 256, uy = fl > 24 ? e[1] * 256 / fl : 0;
            limb(B, c[0] - ux * ex / 256, c[1] - uy * ex / 256, r, c[0] + ux * ex / 256, c[1] + uy * ex / 256, r);
        }
    // the bust, on the front of the ribcage: which way that faces comes from her shoulders and spine
    int up[3], lat[3], un;
    for (int k = 0; k < 3; k++) up[k] = j[NECK][k] - j[SP2][k], lat[k] = ax[0][k] * 256 / n0;
    un = isq(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]) + 1;
    for (int k = 0; k < 3; k++) up[k] = up[k] * 256 / un;
    int fw[2] = {(up[1] * lat[2] - up[2] * lat[1]) / 256, (up[2] * lat[0] - up[0] * lat[2]) / 256};
    for (int side = -1; side <= 1; side += 2) {
        int top[2], c[2];
        for (int k = 0; k < 2; k++) {
            int sm = (j[SHL][k] + j[SHR][k]) / 2, at = side * lat[k] * 27 / 256;
            top[k] = (sm * 3 + j[SP3][k]) / 4 + at + fw[k] * 16 / 256, c[k] = (sm + j[SP3][k] * 3) / 4 + at + fw[k] * 42 / 256;
        }
        LIMB(B, top, 22, c, 28); // slopes out from the collarbone, rounds back under
    }
}

static void leg(const int *hip, const int *knee, const int *ankle, const int *toe) {
    int m[2], c[2], lx = (hip[0] + ankle[0]) / 2 - knee[0], ly = (hip[1] + ankle[1]) / 2 - knee[1], ln = isq(lx * lx + ly * ly);
    int k = ln > 160 ? 160 : ln; // the calf fills out behind the knee as it bends
    for (int i = 0; i < 2; i++) m[i] = (hip[i] + knee[i]) / 2, c[i] = knee[i] + (ankle[i] - knee[i]) * 5 / 16 + (i ? ly : lx) * (6 + k / 40) / (ln + 16);
    LIMB(B, hip, 38, m, 33);
    LIMB(B, m, 33, knee, 22);
    LIMB(B, knee, 22, c, 24);
    int s[2] = {(c[0] + ankle[0] * 2) / 3, (c[1] + ankle[1] * 2) / 3};
    LIMB(B, c, 24, s, 15);
    LIMB(B, s, 15, ankle, 12);
    LIMB(B, ankle, 13, toe, 9);
    int heel[2] = {ankle[0] - (toe[0] - ankle[0]) / 5, toe[1] > ankle[1] ? toe[1] : ankle[1] + 20};
    LIMB(B, ankle, 9, heel, 7);
}

static void arm(const int *sh, const int *el, const int *wr, const int *ha, const int *th) {
    int s[2] = {(el[0] + wr[0] * 2) / 3, (el[1] + wr[1] * 2) / 3};
    LIMB(A, sh, 23, el, 17);
    LIMB(A, el, 18, s, 14);
    LIMB(A, s, 14, wr, 10);
    // the hand: a palm and blunt fingertips with real width across, so it's broad facing us and slim edge-on
    int ax = th[0] - wr[0] - (ha[0] - wr[0]) * 31 / 64, ay = th[1] - wr[1] - (ha[1] - wr[1]) * 31 / 64;
    for (int e = -1; e <= 1; e += 2) {
        int k[2] = {(wr[0] * 7 + ha[0] * 9) / 16 + e * ax * 24 / 64, (wr[1] * 7 + ha[1] * 9) / 16 + e * ay * 24 / 64};
        int t[2] = {ha[0] + e * ax * 14 / 64, ha[1] + e * ay * 14 / 64};
        LIMB(A, wr, 10, k, 14);
        LIMB(A, k, 14, t, 11);
    }
    LIMB(A, wr, 9, th, 8); // thumb
}

static void figure(void) {
    read_joints();
    torso();
    leg(j[HIL], j[KNL], j[ANL], j[TOL]), leg(j[HIR], j[KNR], j[ANR], j[TOR]);
    arm(j[SHL], j[ELL], j[WRL], j[HAL], j[THL]), arm(j[SHR], j[ELR], j[WRR], j[HAR], j[THR]);
    int yoke[2][2]; // collarbones: her shoulders always meet her arms
    for (int k = 0; k < 2; k++) yoke[0][k] = (j[NECK][k] * 3 + j[SP3][k]) / 4, yoke[1][k] = (j[NECK][k] + j[SP3][k]) / 2;
    LIMB(B, yoke[0], 26, j[SHL], 22), LIMB(B, yoke[0], 26, j[SHR], 22), LIMB(B, yoke[1], 34, j[SHL], 20), LIMB(B, yoke[1], 34, j[SHR], 20);
    LIMB(B, j[NECK], 24, j[SKULL], 19);
    int up[2] = {j[HEAD][0] - j[SKULL][0], j[HEAD][1] - j[SKULL][1]};
    int crown[2] = {j[HEAD][0] + up[0] / 5 - j[FACE][0] * 8 / 256, j[HEAD][1] + up[1] / 5}, jaw[2] = {j[HEAD][0] - up[0] / 2 + j[FACE][0] * 14 / 256, j[HEAD][1] - up[1] / 2 - j[FACE][1] * 14 / 256};
    LIMB(B, crown, 52, jaw, 32);

    // hair: every lock is rooted at its own place round the back of her head and hangs in 3D
    int tip[2][2] = {{j[HAL][0], j[HAL][1]}, {j[HAR][0], j[HAR][1]}};
    int hcx = crown[0] * 16, hcy = (crown[1] - 8) * 16, headz = j[HEAD][2] * 16, nkx = (j[NECK][0] * 3 + j[SP3][0]) / 4 * 16, nkz = (j[NECK][2] * 3 + j[SP3][2]) / 4 * 16;
    int mvx = ready ? (hcx - headx) * 5 / 8 : 0, mvy = ready ? (hcy - heady) * 6 / 8 : 0, mvz = ready ? (headz - headpz) * 5 / 8 : 0;
    headx = hcx, heady = hcy, headpz = headz;
    for (int s = 0; s < LOCKS; s++) {
        static const int16_t at[LOCKS] = {-300, -180, -60, 60, 180, 300}; // round from the back of the head
        int ca = icos(at[s]), sa = isin(at[s]), S = 10 * 64 - abs(at[s]) / 5;
        int ox = (-j[FACE][0] * ca - j[FACE][2] * sa) / 256, oz = (-j[FACE][2] * ca + j[FACE][0] * sa) / 256; // which way this root faces
        int rx = hcx + ox * 40 * 16 / 256, rz = headz + oz * 40 * 16 / 256, ry = hcy + abs(at[s]) / 2;
        int (*X)[3] = hq[s], (*P)[3] = ho[s];
        if (!ready)
            for (int i = 0; i < HAIR; i++) X[i][0] = P[i][0] = rx + ox * i / 3, X[i][1] = P[i][1] = ry + i * S, X[i][2] = P[i][2] = rz + oz * i / 3;
        for (int i = 1; i < HAIR; i++) { // most of the head's travel carries straight over; its turning doesn't
            X[i][0] += mvx, P[i][0] += mvx, X[i][1] += mvy, P[i][1] += mvy, X[i][2] += mvz, P[i][2] += mvz;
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
                int bx = X[i][0] - nkx, bz = X[i][2] - nkz, br = isq(bx * bx + bz * bz), min = i < 3 ? 420 : i < 5 ? 520 : 700;
                if (br < min) { // it lies on her neck and shoulders, not inside them
                    if (br < 60) bx = ox, bz = oz, br = 256;
                    X[i][0] = nkx + bx * min / br, X[i][2] = nkz + bz * min / br;
                }
            }
        for (int i = 1; i < HAIR; i++)
            limb(L, X[i - 1][0] / 16, X[i - 1][1] / 16, i == 1 ? 26 : 25 - i * 2, X[i][0] / 16, X[i][1] / 16, i == HAIR - 1 ? 7 : 23 - i * 2);
    }
    memcpy(tipo, tip, sizeof tipo);
    ready = true;
}

static uint32_t stars(int r) { // two depths, sliding past as she travels
    uint32_t m = 0;
    for (int c = 0; c < W; c++) {
        int x = c * Q + 4096 * Q, s1 = (x + cam / 5) / Q, s2 = (x + cam / 2) / Q;
        if (r > 2 && r < 100 && hash((uint32_t)(s1 * 131 + r)) % 260 == 0) m |= 1u << c;
        if (r > 24 && r < 108 && hash((uint32_t)(s2 * 193 + r + 7000)) % 380 == 0) m |= 1u << c;
    }
    return m;
}

static void scene(const in_t *in) {
    static uint32_t keep[H];
    static uint32_t seed;
    if (in->rest && ready) { memcpy(cv, keep, sizeof keep); return; } // hold the pose
    if (in->t == 0) ready = false, T = 0, clock_ = 0, laps = 0, level = 0, cam = 0, seed = 1, memset(dust, 0, sizeof dust);
    level += ((in->wpm > 90 ? 256 : in->wpm * 256 / 90) - level) / 16;
    T += 160;
    clock_ += 256 + level * 64 / 256; // the performance at its real speed, up to a quarter faster while you type
    if (clock_ >= FRAMES * 256) clock_ -= FRAMES * 256, laps++;
    if (T >= 4096 * 256) T -= 4096 * 256;

    memset(B, 0, sizeof B), memset(A, 0, sizeof A), memset(L, 0, sizeof L);
    figure();
    int tip[2][2] = {{j[HAL][0], j[HAL][1]}, {j[HAR][0], j[HAR][1]}};

    // dust off her fingertips; every key throws a little more
    int want = ((T >> 6) % 3 == 0) + in->nkeys * 2;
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

    uint32_t f[H];
    for (int r = 0; r < H; r++) f[r] = B[r] | A[r] | L[r];
    for (int r = 1; r < H - 1; r++) f[r] |= f[r - 1] & f[r + 1] & (f[r] << 1) & (f[r] >> 1); // one clean shape: no pinholes
    for (int r = 0; r < H; r++) {
        uint32_t h = f[r] | f[r] << 1 | f[r] >> 1 | (r ? f[r - 1] : 0) | (r < H - 1 ? f[r + 1] : 0);
        cv[r] = f[r] | (stars(r) & ~(h | h << 1 | h >> 1));
    }
    for (int i = 0; i < DUST; i++) {
        int c = (16 * 256 + (dust[i].x - 16 * 256) * zoom / 256) >> 8, e = (zoom < 256 ? FLOOR : EYE) * 16, r = (e + (dust[i].y - e) * zoom / 256) >> 8;
        if (dust[i].life <= 0 || r < 0 || r >= H || c < 0 || c >= W) continue;
        if (dust[i].life < 14 && (hash((uint32_t)(i * 97 + dust[i].life / 2)) & 1)) continue; // twinkles out
        cv[r] |= 1u << c;
    }
    for (int r = 112; r < H; r++) // mist along the floor
        for (int c = 0; c < W; c++) {
            int g = c * Q + cam, v = isin(g * 22 / Q + T / 8) + isin(g * 41 / Q - T / 8 + r * 20) + isin(r * 30 - T / 16 + g * 9 / Q);
            if (bayer(c, r) < (r - 117) * 11 / 10 + v * 5 / 768) cv[r] |= 1u << c;
        }
    memcpy(keep, cv, sizeof keep);
}
