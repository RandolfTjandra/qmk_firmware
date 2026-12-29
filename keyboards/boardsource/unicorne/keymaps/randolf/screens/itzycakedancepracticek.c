// ITZY "CAKE" Dance Practice (4K). Made with fan-cam (itzy-cake-dance-practice-4k/balanced/32_128_distance).
#include "kit.h"
#include "itzycakedancepracticek/scene.c"

void idle_scene_itzycakedancepracticek(const idle_in_t *in) {
    static uint32_t last = 0, t0 = 0;
    static bool     seen = false;
    idle_in_t       x    = *in;
    if (!seen || in->t < last) t0 = in->t, seen = true; // (re)shown: the scene sees its clock start at 0
    last = in->t;
    x.t  = in->t - t0;
    memset(cv, 0, sizeof(idle_cv));
    scene(&x);
}
