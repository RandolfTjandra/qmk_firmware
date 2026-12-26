#include <stdint.h>
#include "art.h"

static uint32_t cv[128];

static void encore_render(uint32_t t_ms) {
    unsigned f = t_ms / 50 % FRAME_COUNT, row = 0;
    uint32_t last = 0;
    for (unsigned i = offsets[f]; i < offsets[f + 1]; ++i) {
        unsigned code = commands[i];
        if (code & 0x8000) {
            for (unsigned n = code & 0x7fff; n; --n) cv[row++] = last;
        } else {
            last = lines[code];
            cv[row++] = last;
        }
    }
}
