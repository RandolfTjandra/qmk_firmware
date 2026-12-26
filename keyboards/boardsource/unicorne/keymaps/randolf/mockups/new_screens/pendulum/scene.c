// Pendulum wave, seen end-on: 14 bobs hang from one bracket at the top, shortest at the top,
// longest at the bottom. Bob i makes (PW_N0 + 13 - i) swings per PW_T ms, so they start in a line,
// drift into travelling waves and snakes, split into groups, and line up again every PW_T.
// Typing runs the clock a little faster. After a long pause the swing dies away and they hang
// still; the next keypress releases them all together again. Integer maths only.

#define PW_NP   14
#define PW_PIVR 6           // pivot row (centre of the bracket)
#define PW_R0   24          // centre row of the top bob
#define PW_DR   7           // row step between bobs
#define PW_T    60000u      // full pattern cycle, ms
#define PW_N0   36          // swings per cycle of the longest (slowest) pendulum
#define PW_AMP  (12 * 256)  // swing, 1/256 px
#define PW_XC   (15 * 256 + 128) // centre line, col 15.5
#define PW_CALM 8000        // idle ms before the swing starts dying away

// string: only its lowest PW_STUB rows, pointing back up at the hook. Full strings (even dotted)
// from one hook turn into a noisy wedge at 32 px; the stubs keep each bob reading as hanging.
#define PW_STUB 5
static void pw_string(int br, int bx) {
    int pr = PW_PIVR + 2, span = br - pr;
    for (int r = br - PW_STUB; r < br; r++) {
        int x = PW_XC + (bx - PW_XC) * (r - pr) / span;
        px(r, (x + 128) >> 8);
    }
}

static void pw_bob(int rc, int x256) {
    int c0 = (x256 - 2 * 256 + 128) >> 8; // 4x4 with the corners cut, centred on x
    cv[rc - 2] |= sh(0x6, c0);
    cv[rc - 1] |= sh(0xf, c0);
    cv[rc] |= sh(0xf, c0);
    cv[rc + 1] |= sh(0x6, c0);
}

static void scene(const in_t *in) {
    static uint32_t tau = 0;    // pattern clock, ms, wraps at PW_T
    static int env = 256;       // swing envelope 0..256
    static int hist[3][PW_NP];  // previous bob x (1/256 px), newest first, for the trail
    static bool primed = false;

    if (in->rest) env = 0;
    else if (in->idle < PW_CALM) {
        if (env == 0) tau = 0;  // released together, all from the same side
        env += (256 - env) / 6 + (env < 256);
    } else if (env > 0) {
        env -= env / 40 + 1;    // swing dies away over ~5 s
        if (env < 0) env = 0;
    }
    if (env > 0) tau = (tau + 50 + 50 * in->wpm / 150) % PW_T; // up to ~1.6x while typing fast

    // bracket: a short beam with a hanger
    cv[1] = 0x00ffff00;
    cv[2] = 0x00555500 | 0x00800100;
    cv[3] = 0x00018000;
    cv[4] = 0x00018000;
    cv[5] = 0x0003c000;
    cv[6] = 0x00018000;

    int x[PW_NP];
    for (int i = 0; i < PW_NP; i++) {
        uint32_t k = PW_N0 + (PW_NP - 1 - i); // shortest pendulum swings fastest
        int ph = (int)((k * tau * 1024u / PW_T) & 1023);
        x[i] = PW_XC + (int)((int32_t)PW_AMP * env / 256 * icos(ph) / 256);
    }
    if (!primed) { for (int k = 0; k < 3; k++) for (int i = 0; i < PW_NP; i++) hist[k][i] = x[i]; primed = true; }

    for (int i = 0; i < PW_NP; i++) pw_string(PW_R0 + i * PW_DR - 2, x[i]);
    // faint trail: the bob's centre row at its last positions, thinning out
    if (env > 0)
        for (int i = 0; i < PW_NP; i++) {
            int rc = PW_R0 + i * PW_DR;
            int c0 = (hist[0][i] + 128) >> 8, c1 = (hist[1][i] + 128) >> 8;
            px(rc - 1, c0), px(rc, c0);   // where it was a frame ago
            px((i & 1) ? rc - 1 : rc, c1); // and one more, fainter
        }
    for (int i = 0; i < PW_NP; i++) pw_bob(PW_R0 + i * PW_DR, x[i]);

    if (env > 0) {
        for (int k = 2; k > 0; k--) for (int i = 0; i < PW_NP; i++) hist[k][i] = hist[k - 1][i];
        for (int i = 0; i < PW_NP; i++) hist[0][i] = x[i];
    } else for (int k = 0; k < 3; k++) for (int i = 0; i < PW_NP; i++) hist[k][i] = x[i];
}
