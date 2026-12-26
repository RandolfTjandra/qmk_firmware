// Idle screen "antfarm": the scene is in antfarm/scene.c (prototyped in mockups/new_screens/antfarm).
#include "kit.h"
#include "antfarm/scene.c"

void idle_scene_antfarm(const idle_in_t *in) {
    static uint32_t last = 0, t0 = 0;
    static bool     seen = false;
    idle_in_t       x    = *in;
    if (!seen || in->t < last) t0 = in->t, seen = true; // (re)shown: the scene sees its clock start at 0
    last = in->t;
    x.t  = in->t - t0;
    memset(cv, 0, sizeof(idle_cv));
    scene(&x);
}
