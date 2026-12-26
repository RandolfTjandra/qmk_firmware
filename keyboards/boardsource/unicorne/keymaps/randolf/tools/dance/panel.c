// Runs scene.c the way the keyboard does and writes what the panel shows: 128 rows of 32 bits per 50 ms frame.  panel <frames> <rest frames>
#include "kit.h"
#include "scene.c"
int main(int argc, char **argv) {
    int n = atoi(argv[1]), rest = atoi(argv[2]);
    for (int i = 0; i < n + rest; i++) {
        in_t in = {.t = i * 50u, .rest = i >= n};
        memset(cv, 0, sizeof cv);
        scene(&in);
        fwrite(cv, 4, H, stdout);
    }
    return argc < 3;
}
