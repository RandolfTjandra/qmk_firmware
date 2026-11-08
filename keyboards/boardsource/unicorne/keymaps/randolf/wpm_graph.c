#include "wpm_graph.h"
static uint8_t samples[WPM_GRAPH_W];
static uint8_t head = 0; // index of the oldest sample

void wpm_graph_push(uint8_t wpm) {
    samples[head] = wpm;
    head = (uint8_t)((head + 1) % WPM_GRAPH_W);
}

static void set_px(uint8_t *buf, int r, int c) { // upright -> panel (screen is sideways)
    if (r < 0 || r > 127 || c < 0 || c > 31) return;
    int x = 127 - r, y = c;
    buf[(y / 8) * 128 + x] |= (uint8_t)(1 << (y % 8));
}

void wpm_graph_draw(uint8_t *buf) {
    const int bottom = WPM_GRAPH_TOP + WPM_GRAPH_H - 1;
    for (int i = 0; i < WPM_GRAPH_W; i++) {
        uint8_t w = samples[(head + i) % WPM_GRAPH_W];
        int h = w >= WPM_GRAPH_MAX ? WPM_GRAPH_H - 1 : (w * (WPM_GRAPH_H - 1)) / WPM_GRAPH_MAX;
        int c = WPM_GRAPH_LEFT + i;
        set_px(buf, bottom, c);                              // baseline
        if (h > 0) {
            set_px(buf, bottom - h, c);                      // the line itself
            for (int r = bottom - h + 1; r < bottom; r++)    // sparse fill under it
                if ((r + c) % 3 == 0) set_px(buf, r, c);
        }
        if (i % 2 == 0) set_px(buf, bottom - (60 * (WPM_GRAPH_H - 1)) / WPM_GRAPH_MAX, c); // dotted 60 WPM guide
    }
}
