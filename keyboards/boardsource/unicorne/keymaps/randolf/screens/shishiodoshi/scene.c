// shishiodoshi: a bamboo deer-scarer in a garden corner. Seated 32x128, integer maths only.
// Drops fill the pivoting tube (each keypress = a drop); when full it tips, pours into the
// stone basin, swings back and clacks on the rock.

#define PR 84       // pivot row
#define PC 7        // pivot col
#define L1 22       // pivot -> mouth length
#define L2 8        // pivot -> closed back end
#define A_UP 165    // resting (empty) angle, 1024 = a turn (about 58 deg)
#define A_FULL 130  // angle just before tipping
#define A_DOWN (-80)
#define FULL 22
#define GROUND 112
#define SPOUT_C 19  // column the spout drips on
#define SPOUT_R 55  // row of the drip bead
#define BAS_R 102   // basin rim centre row
#define BAS_C 23    // basin centre col

enum { S_FILL, S_TIP, S_POUR, S_RET };
static int st = S_FILL, stt = 0, fill = 0;
static int ang16 = A_UP * 16, vel16 = 0, ang_from16 = 0;
static int drip_clock = 0, bead = 0;
typedef struct { int r8, v8, on; } drop_t;   // row in 1/8 px, speed in 1/8 px per frame
static drop_t drops[12];
typedef struct { int age, c; } rip_t;
static rip_t rips[4];
typedef struct { int r8, c8, vr8, vc8, life; } spk_t;
static spk_t spk[10];
static int pour_c = 25;
static int kan = 0, shake = 0, pour_amt = 0;
static uint32_t frame_no = 0;

static int lsin(int a16) { int a = a16 >> 4, f = a16 & 15; int s0 = isin(a), s1 = isin(a + 1); return s0 + (s1 - s0) * f / 16; }
static int lcos(int a16) { return lsin(a16 + 256 * 16); }

// tube membership in its own frame: u along the tube (256 = 1 px), v across (positive = upper side)
static int tube_in(int u, int v) {
    if (v > 800 || v < -800) return 0;
    if (u < -L2 * 256) return 0;
    if (u > L1 * 256 - v) return 0; // slanted mouth cut: the lower lip is longer, so it opens upwards under the spout
    return 1;
}

static int tS, tC;
static int tube_at(int r, int c) {
    int dx = c - PC, dy = PR - r;
    return tube_in(dx * tC + dy * tS, -dx * tS + dy * tC);
}
static void draw_tube(int S, int C) {
    tS = S; tC = C;
    for (int r = 40; r < 112; r++) {
        for (int c = 0; c < W; c++) {
            if (!tube_at(r, c)) continue;
            int dx = c - PC, dy = PR - r;
            int u = dx * C + dy * S;
            int edge = !tube_at(r - 1, c) || !tube_at(r + 1, c) || !tube_at(r, c - 1) || !tube_at(r, c + 1);
            int node = (u > 11 * 256 && u <= 12 * 256);
            if (edge || node) px(r, c); else unpx(r, c);
        }
    }
}

// a bamboo leaf: lance shape from (r0,c0) in direction a (1024 = turn, 0 = right, 256 = up)
static void leaf(int r0, int c0, int a, int len, int wid, int curve) {
    int cr = r0 * 256, cc = c0 * 256;
    for (int k = 0; k <= len * 2; k++) {
        int ak = a + curve * k / (len * 2);              // droops as it goes
        int dc = icos(ak), dr = -isin(ak);
        int s = k * 256 / (len * 2);                       // 0..256 along the leaf
        int hw = s < 80 ? wid * s / 80 : wid * (256 - s) / 176; // in 1/256 px
        for (int w = -hw; w <= hw; w += 96) {
            int r = (cr + dc * w / 256 + 128) >> 8, c = (cc - dr * w / 256 + 128) >> 8;
            px(r, c);
        }
        cr += dr / 2; cc += dc / 2;
    }
}

static void draw_scene(void) {
    // ground line and raked gravel (soft waves)
    for (int c = 0; c < W; c++) px(GROUND, c);
    for (int k = 0; k < 3; k++) {
        int r0 = 117 + k * 4;
        for (int c = 0; c < W; c++) {
            int r = r0 + (isin(c * 40 + k * 300) > 100 ? 1 : 0);
            if (((c + k * 2) & 3) != 3) px(r, c);
        }
    }
    // rock under the back end: an irregular boulder, outline + speckled body
    static const int8_t rl[] = { 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    static const int8_t rrt[] = { 3, 4, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6 };
    int rock_top = GROUND - 19;
    for (int i = 0; i < 19; i++) {
        int r = rock_top + i;
        for (int c = rl[i]; c <= rrt[i]; c++) {
            int edge = i == 0 || c == rrt[i] || c == rl[i] || c > rrt[i - 1] || c < rl[i - 1];
            if (edge || ((r + c * 3) % 5 == 0)) px(r, c);
        }
    }
    // pivot post (behind the tube)
    for (int r = PR + 1; r < GROUND; r++) { px(r, PC); px(r, PC + 1); }
    // stone basin: rim ellipse 16x6 around (BAS_R, BAS_C+0.5), water inside, tapered body below
    for (int r = BAS_R - 4; r < GROUND; r++) {
        for (int c = BAS_C - 9; c <= BAS_C + 9; c++) {
            int X = 2 * (c - BAS_C) - 1, Y = 2 * (r - BAS_R);
            int outer = X * X * 64 + Y * Y * 256 <= 16384;
            int water = X * X * 25 + Y * Y * 144 <= 3600;
            if (r <= BAS_R) { if (outer && !water) px(r, c); else if (outer) unpx(r, c); continue; }
            int hw2 = 16 - (r - BAS_R) * 4 / 9;    // half width in half pixels
            if (X < -hw2 || X > hw2) continue;
            if (water) { unpx(r, c); continue; }
            if (outer) { px(r, c); continue; }
            if (X <= -hw2 + 1 || X >= hw2 - 1) px(r, c);
            else if (X > 2 && bayer(c, r) < (X > 8 ? 6 : 3)) px(r, c); // shade on the right
            else unpx(r, c);
        }
    }
    // kakei: a vertical culm at the top right feeding a horizontal spout
    for (int r = 0; r <= 54; r++) {
        px(r, 25); px(r, 30);
        if (r % 17 == 10 && r < 50) for (int c = 25; c <= 30; c++) px(r, c);
        
    }
    // spout: a short horizontal pipe with an oblique cut end
    for (int c = SPOUT_C; c <= 30; c++) { px(50, c); px(54, c); }
    for (int r = 51; r < 54; r++) unpx(r, 25);
    for (int r = 51; r < 54; r++) for (int c = SPOUT_C - 1; c < 25; c++) unpx(r, c);
    px(51, SPOUT_C - 1); px(52, SPOUT_C - 1); px(53, SPOUT_C); px(50, SPOUT_C + 1);
    // bamboo leaves from the culm's nodes
    leaf(10, 25, 512 - 40, 14, 200, 130);
    leaf(11, 25, 512 + 90, 11, 170, 90);
    leaf(27, 25, 512 - 10, 13, 200, 120);
    leaf(28, 25, 512 + 130, 8, 150, 60);
}

static const char *KA[] = { "..#...", "######", "..#..#", "..#..#", ".#...#", "#..##." };
static const char *NN[] = { "##....", "..#..#", ".....#", "....#.", "..##..", "##...." };
static void glyph(const char **g, int r0, int c0, int level) {
    for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) if (g[i][j] == '#' && bayer(c0 + j, r0 + i) < level) px(r0 + i, c0 + j);
}

static void scene(const in_t *in) {
    frame_no++;
    if (in->rest) {
        // settle into a still pose: tube resting on its target, nothing in flight
        if (st != S_FILL) { st = S_FILL; fill = 0; }
        ang16 = (A_UP - (A_UP - A_FULL) * fill / FULL) * 16; vel16 = 0;
        memset(drops, 0, sizeof drops); memset(rips, 0, sizeof rips); memset(spk, 0, sizeof spk);
        kan = shake = pour_amt = 0; bead = 0;
    } else {
        stt++;
        // --- water source ---
        int spawn = in->nkeys;
        if (in->idle > 1200) {
            drip_clock++;
            bead = drip_clock >= 22 ? 2 : drip_clock >= 14 ? 1 : 0;
            if (drip_clock >= 28) { spawn++; drip_clock = 0; bead = 0; }
        } else { drip_clock = 0; bead = in->wpm > 20 ? 1 : 0; }
        for (int k = 0; k < spawn; k++)
            for (int i = 0; i < 12; i++) if (!drops[i].on) { drops[i] = (drop_t){ SPOUT_R * 8 + k * 6, 4 + k * 2, 1 }; break; }

        // --- tube state machine ---
        int target16 = (A_UP - (A_UP - A_FULL) * fill / FULL) * 16;
        if (st == S_FILL) {
            int acc = (target16 - ang16) / 6 - vel16 / 3;
            vel16 += acc; ang16 += vel16;
            if (ang16 > A_UP * 16) { ang16 = A_UP * 16; if (vel16 > 0) vel16 = -vel16 * 3 / 10; }
            if (fill >= FULL && vel16 > -8 && vel16 < 8) { st = S_TIP; stt = 0; ang_from16 = ang16; }
        } else if (st == S_TIP) {
            int s = stt * 256 / 9; if (s > 256) s = 256;
            int e = (s * s / 256 + ease(s)) / 2; // ease in, settle out
            ang16 = ang_from16 + (A_DOWN * 16 - ang_from16) * e / 256;
            if (stt >= 9) { st = S_POUR; stt = 0; vel16 = -40; }
        } else if (st == S_POUR) {
            pour_c = PC + ((L1 + 2) * lcos(ang16) + 3 * lsin(ang16)) / 256 - 2;
            int acc = (A_DOWN * 16 - ang16) / 5 - vel16 / 3;
            vel16 += acc; ang16 += vel16;
            pour_amt = stt < 2 ? 2 + stt : stt < 9 ? 4 : 14 - stt;
            if (pour_amt < 0) pour_amt = 0;
            fill = FULL * (16 - stt) / 16; if (fill < 0) fill = 0;
            if (stt == 1 || stt == 9) for (int i = 0; i < 4; i++) if (!rips[i].age) { rips[i] = (rip_t){ 1, pour_c }; break; }
            if (stt >= 1 && stt <= 9 && (stt & 1))
                for (int i = 0; i < 10; i++) if (!spk[i].life) {
                    int hv = hash(frame_no * 7 + i);
                    spk[i] = (spk_t){ (BAS_R - 1) * 8, pour_c * 8, -10 - (int)(hv % 6), (int)(hv >> 8) % 9 - 4, 7 };
                    if (i & 1) break;
                }
            if (stt >= 16) { st = S_RET; stt = 0; ang_from16 = ang16; pour_amt = 0; fill = 0; }
        } else if (st == S_RET) {
            int s = stt * 256 / 8; if (s > 256) s = 256;
            int e = s * s / 256 * s / 256; // accelerating swing
            ang16 = ang_from16 + (A_UP * 16 - ang_from16) * e / 256;
            if (stt >= 8) { st = S_FILL; stt = 0; ang16 = A_UP * 16; vel16 = -30; kan = 26; shake = 4; }
        }

        // --- drops ---
        for (int i = 0; i < 12; i++) {
            if (!drops[i].on) continue;
            drops[i].v8 += 2; drops[i].r8 += drops[i].v8;
        }
        // --- ripples / sparks / fx ---
        for (int i = 0; i < 4; i++) if (rips[i].age) { rips[i].age++; if (rips[i].age > 22) rips[i].age = 0; }
        for (int i = 0; i < 10; i++) if (spk[i].life) { spk[i].vr8 += 3; spk[i].r8 += spk[i].vr8; spk[i].c8 += spk[i].vc8; if (--spk[i].life == 0 || spk[i].r8 > (BAS_R + 1) * 8) spk[i].life = 0; }
        if (kan) kan--;
        if (shake) shake--;
    }

    // ================= draw =================
    draw_scene();

    // ripples in the basin water (concentric ellipses, clipped to the water)
    for (int i = 0; i < 4; i++) {
        if (!rips[i].age) continue;
        int R = 2 + rips[i].age * 14 / 22; // radius in half pixels
        for (int r = BAS_R - 3; r <= BAS_R + 3; r++)
            for (int c = BAS_C - 7; c <= BAS_C + 8; c++) {
                int X = 2 * (c - BAS_C) - 1, Y = 2 * (r - BAS_R);
                if (X * X * 25 + Y * Y * 144 > 3600 - 300) continue; // inside the water, off the rim
                int dx = 2 * (c - rips[i].c), dy = (r - BAS_R) * 5;
                int d2 = dx * dx + dy * dy;
                if (d2 >= R * R - R - 2 && d2 <= R * R + R + 2 && (rips[i].age < 14 || bayer(c, r) < (22 - rips[i].age) * 2)) px(r, c);
            }
    }

    int S = lsin(ang16), C = lcos(ang16);
    draw_tube(S, C);
    // pivot pin: a lit ring with a dark centre
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) px(PR + dr, PC + dc);
    unpx(PR, PC);

    // tip of the lower lip, in pixels: water pours over it
    int mr = PR - ((L1 + 2) * S - 3 * C) / 256, mc = PC + ((L1 + 2) * C + 3 * S) / 256;

    // drip bead at the spout
    if (bead >= 1) px(SPOUT_R, SPOUT_C);
    if (bead >= 2) { px(SPOUT_R + 1, SPOUT_C); }
    // falling drops
    for (int i = 0; i < 12; i++) {
        if (!drops[i].on) continue;
        int r = drops[i].r8 / 8;
        int hit = 0;
        for (int rr = drops[i].r8 / 8 - drops[i].v8 / 8; rr <= r && !hit; rr++) {
            if (rr < SPOUT_R + 1) continue;
            if (rr >= GROUND || getpx(rr + 1, SPOUT_C)) { hit = 1; r = rr; }
        }
        if (hit && st == S_FILL && r > mr - 10) { if (fill < FULL) fill++; vel16 -= 10; }
        if (hit) { drops[i].on = 0; continue; }
        px(r, SPOUT_C); if (drops[i].v8 > 10) px(r - 1, SPOUT_C);
    }
    // trickle stream when typing fast
    if (!in->rest && in->wpm >= 60 && st == S_FILL) {
        for (int r = SPOUT_R; r < mr - 1; r++) if (((r + (int)frame_no * 2) & 3) != 0) px(r, SPOUT_C);
    }
    // pour stream from the mouth into the basin: a falling column, thick at first
    if (pour_amt > 0) {
        int r0 = mr + 1, c0 = mc - 1;
        for (int r = r0; r < BAS_R; r++) {
            int k = r - r0;
            if (pour_amt <= 2 && ((r + (int)frame_no) % 3 == 0)) continue; // thinning trickle
            px(r, c0 - (k > 3)); if (pour_amt >= 3) px(r, c0 - 1 - (k > 3));
        }
    }
    for (int i = 0; i < 10; i++) if (spk[i].life) px(spk[i].r8 / 8, spk[i].c8 / 8);

    // clack: カン floats up beside the rock and fades
    if (kan) {
        int lvl = kan > 18 ? 16 : kan * 16 / 18;
        int lift = (26 - kan) / 6;
        glyph(KA, 62 - lift, 0, lvl);
        glyph(NN, 70 - lift, 0, lvl);
    }

    // camera shake on the clack
    if (shake) {
        int dy = (shake & 1) ? 1 : -1, dx = shake >= 3 ? 1 : 0;
        uint32_t tmp[H];
        for (int r = 0; r < H; r++) { int sr = r - dy; tmp[r] = (sr >= 0 && sr < H) ? sh(cv[sr], dx) : 0; }
        memcpy(cv, tmp, sizeof cv);
    }
}
