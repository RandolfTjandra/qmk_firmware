#include <stdio.h>
#include "encore.c"

int main(void) {
    for (unsigned f = 0; f <= FRAME_COUNT; ++f) {
        encore_render(f * 50);
        if (fwrite(cv, sizeof cv, 1, stdout) != 1) return 1;
    }
}
