// WANNABE. Made with fan-cam (wannabe/split/32_128_shaded).
#include "kit.h"
#ifdef DANCE_SIDE_LEFT // each half has its own (rules.mk)
#    include "balanced/left/scene.c"
#else
#    include "balanced/right/scene.c"
#endif

void idle_scene_balanced(const idle_in_t *in) {
    static uint32_t last = 0, t0 = 0;
    static bool     seen = false;
    idle_in_t       x    = *in;
    if (!seen || in->t < last) t0 = in->t, seen = true; // (re)shown: the scene sees its clock start at 0
    last = in->t;
    x.t  = in->t - t0;
    memset(cv, 0, sizeof(idle_cv));
    scene(&x);
}
