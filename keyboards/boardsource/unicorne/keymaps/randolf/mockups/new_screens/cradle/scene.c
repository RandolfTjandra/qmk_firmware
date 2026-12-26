// Newton's cradle: four shaded balls on long strings under a frame. The end balls swing out
// and click in turn with a fixed pendulum period (amplitude never changes the timing). Each
// keypress adds energy; when typing stops it bleeds away over several seconds until still.
// Integer maths only.

#define CR_N      4    // balls
#define CR_D      5    // ball diameter (px)
#define CR_BAR    9    // top beam row
#define CR_PIV    12   // strings hang from this row
#define CR_BALL   94   // top row of the balls
#define CR_BASE   111  // top row of the plinth
#define CR_X0     6    // left edge of the first ball
#define CR_AMAX   (4 * 256 + 96) // max swing, 1/256 px (stays clear of the posts)
#define CR_KICK   40   // energy per keypress
#define CR_PSTEP  683  // phase per frame in 1/16 units of a 1024 turn: 1.2 s cycle

// 5x5 ball: '#' lit; the lower-right rim is cut away as shade, which also separates touching balls
static const char *cr_ball[CR_D] = {
    ".###.",
    "#####",
    "#####",
    "####.",
    ".##..",
};

static void cr_draw_ball(int r0, int c0) {
    for (int y = 0; y < CR_D; y++)
        for (int x = 0; x < CR_D; x++) {
            char ch = cr_ball[y][x];
            if (ch == '#') px(r0 + y, c0 + x);
        }
}

static void cr_frame(void) {
    // beam: two solid rows, a dithered underside, little end caps
    cv[CR_BAR] = 0x7ffffffe;
    cv[CR_BAR + 1] = 0xffffffff;
    cv[CR_BAR + 2] = 0x55555555 | 0x80000001;
    // posts down the edges
    for (int r = CR_BAR + 2; r < CR_BASE; r++) px(r, 0), px(r, 31);
    // plinth: a lit top edge, a dithered face, a lit foot
    cv[CR_BASE] = 0xffffffff;
    for (int r = CR_BASE + 1; r < CR_BASE + 6; r++) cv[r] = dither_mask(r, 1 + (r - CR_BASE)) | 0x80000001;
    cv[CR_BASE + 6] = 0xffffffff;
    cv[CR_BASE + 7] = 0x7ffffffe;
}

static void scene(const in_t *in) {
    static int amp = 3 * 256;    // energy, as swing amplitude in 1/256 px
    static int shown = 3 * 256;  // smoothed amplitude actually drawn
    static uint32_t ph = 0;      // phase, 1/16 units of a 1024 turn
    static int prev_s = 0, flash = 0, flash_side = 0;

    if (in->rest) amp = shown = 0;
    else {
        amp += CR_KICK * in->nkeys;
        if (amp > CR_AMAX) amp = CR_AMAX;
        amp -= (amp * 3 >> 8) + (amp > 0); // ~1.2% a frame (~10 s to settle), then a last linear trickle to 0
        if (amp < 0) amp = 0;
        shown += (amp - shown) / 4 + (amp > shown) - (amp < shown);
    }

    int s = 0;
    if (shown > 0) {
        ph += CR_PSTEP;
        s = isin((int)(ph >> 4));
        // click: the swinging ball has just come back through the middle
        if (((prev_s < 0 && s >= 0) || (prev_s > 0 && s <= 0)) && shown >= 384) flash = 2, flash_side = prev_s < 0 ? 0 : 1;
    } else s = 0;
    prev_s = s;

    int off = (shown * s + (s >= 0 ? 32768 : -32768)) / 65536; // whole px, rounded
    if (off > 4) off = 4;
    if (off < -4) off = -4;

    cr_frame();
    for (int i = 0; i < CR_N; i++) {
        int dx = 0;
        if (i == 0 && off < 0) dx = off;
        if (i == CR_N - 1 && off > 0) dx = off;
        int c0 = CR_X0 + i * CR_D, cx = c0 + CR_D / 2;
        // a ball swinging out rises on its arc (exaggerated so the swing reads at this size)
        int lift = (dx * dx + 6) / 12;
        line(CR_PIV + 1, cx, CR_BALL - 1 - lift, cx + dx);
        cr_draw_ball(CR_BALL - lift, c0 + dx);
        // its soft shadow on the plinth's top edge
        for (int c = cx + dx - 1; c <= cx + dx + 1; c++) unpx(CR_BASE, c);
    }

    if (flash > 0 && !in->rest) {
        int c = flash_side == 0 ? CR_X0 + CR_D - 1 : CR_X0 + (CR_N - 1) * CR_D - 1; // the struck seam
        int r = CR_BALL - 2;
        if (flash == 2) { // a little burst over the struck seam: a tick and two rays
            px(r, c), px(r, c + 1), px(r - 2, c), px(r - 2, c + 1), px(r - 3, c), px(r - 3, c + 1);
            px(r - 1, c - 2), px(r - 2, c - 3), px(r - 1, c + 3), px(r - 2, c + 4);
        } else px(r - 4, c), px(r - 4, c + 1), px(r - 3, c - 3), px(r - 3, c + 4);
        flash--;
    }
}
