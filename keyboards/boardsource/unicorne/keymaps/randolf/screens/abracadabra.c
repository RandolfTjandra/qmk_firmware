// Brown Eyed Girls, Abracadabra. Made with tools/dance (dances/abracadabra, version balanced).
#include "kit.h"
#include "abracadabra/scene.c"

void idle_scene_abracadabra(const idle_in_t *in) {
    static uint32_t last = 0, t0 = 0;
    static bool     seen = false;
    idle_in_t       x    = *in;
    if (!seen || in->t < last) t0 = in->t, seen = true; // (re)shown: the scene sees its clock start at 0
    last = in->t;
    x.t  = in->t - t0;
    memset(cv, 0, sizeof(idle_cv));
    scene(&x);
}
