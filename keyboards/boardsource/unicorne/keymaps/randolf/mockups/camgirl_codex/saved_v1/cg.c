// Silent night on the pier. The driver supplies uint32_t cv[128].
// Bit 0 is the left edge. All motion and drawing are baked by art.py.
#include "art.h"

#define CG_LOOP (CG_FRAMES * 50)

static uint32_t cg_previous[128];

// Reconstruct the next frame from its predecessor. The prediction occupies
// cv until the last row is decoded. No extra scratch frame or heap is needed.
static const uint8_t *cg_decode(const uint8_t *src) {
    for (int top = 0; top < 128; top += CG_STRIP) {
        int vector = *src++;
        int dx = (vector & 7) - 4;
        int dy = (vector >> 3) - 16;
        for (int r = top; r < top + CG_STRIP; r++) {
            int y = r - dy;
            uint32_t row = y >= 0 && y < 128 ? cg_previous[y] : 0;
            cv[r] = dx < 0 ? row >> -dx : row << dx;
        }
    }

    // Binary range decoder. Each picture starts with its own 32-bit window.
    uint32_t code = 0, range = UINT32_MAX;
    for (int i = 0; i < 4; i++) code = (code << 8) | *src++;

    uint32_t last = 0;
    for (int y = 0; y < 128; y++) {
        uint32_t row = cv[y];
        uint32_t left = row ^ (row << 1), right = row ^ (row >> 1);
        uint32_t up = row ^ (y ? cv[y - 1] : 0);
        uint32_t down = row ^ (y < 127 ? cv[y + 1] : 0);
        uint32_t diff = 0, previous_bit = 0;
        for (int x = 0; x < 32; x++) {
            // Four edges in the prediction, plus four already decoded
            // changes (NW, N, NE, W). See residual() in pack.py.
            unsigned edges = ((left >> x) & 1) | (((right >> x) & 1) << 1) |
                             (((up >> x) & 1) << 2) | (((down >> x) & 1) << 3);
            unsigned changes = (((last << 1) >> x) & 1) | (((last >> x) & 3) << 1) | (previous_bit << 3);
            uint32_t split = (range >> 8) * cg_odds[edges | (changes << 4)];
            previous_bit = code < split;
            if (previous_bit) {
                diff |= 1u << x;
                range = split;
            } else {
                code -= split;
                range -= split;
            }
            if (range < (1u << 24)) {
                range <<= 8;
                code = (code << 8) | *src++;
            }
        }
        cg_previous[y] = row ^ diff;
        last = diff;
    }
    return src;
}

void cg_render(uint32_t t_ms) {
    static int current = -1;
    static const uint8_t *next;
    int frame = (t_ms % CG_LOOP) / 50;
    int group = frame / CG_GROUP;
    int first = group * CG_GROUP;
    // Random access, dropped frames and wrapping all use the same path.
    // At normal playback each call decodes just one picture.
    if (current < first || current > frame) {
        memset(cg_previous, 0, sizeof cg_previous);
        next = cg_stream + cg_seek[group];
        current = first - 1;
    }
    while (current < frame) {
        next = cg_decode(next);
        current++;
    }
    memcpy(cv, cg_previous, sizeof cg_previous);
}
