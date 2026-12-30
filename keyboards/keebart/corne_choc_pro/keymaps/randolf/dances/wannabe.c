// WANNABE. Made with fan-cam (wannabe/split/64_128_shaded).
#include "wide_kit.h"
#ifdef DANCE_SIDE_LEFT // each half has its own (rules.mk)
#    include "wannabe/left/scene.c"
#else
#    include "wannabe/right/scene.c"
#endif

void wide_scene_wannabe(const idle_in_t *in, uint8_t *up) {
    static uint32_t last = 0, t0 = 0;
    static bool     seen = false;
    idle_in_t       x    = *in;
    if (!seen || in->t < last) t0 = in->t, seen = true; // (re)shown: the scene sees its clock start at 0
    last = in->t;
    x.t  = in->t - t0;
    memset(cv, 0, sizeof(wide_cv));
    scene(&x);
    wide_out(up);
}
