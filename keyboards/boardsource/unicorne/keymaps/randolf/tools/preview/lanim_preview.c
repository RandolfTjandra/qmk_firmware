// Runs layer_anim.c (the main layer's idle animations) on a desktop and writes left-screen
// frames (512-byte raw buffers, 50 ms apart) to stdout.
//   lanim_preview anim <n> <frames>   one animation, start to finish
//   lanim_preview timeline            idle 3 s to 64 s on main: the real schedule
// Built and used by tools/preview/lanim_preview.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "layer_anim.h"
#include "lib/oled.h"

int main(int argc, char **argv) {
    const char *const imgs[5] = {layer0_img, layer1_img, layer2_img, layer3_img, layer4_img};
    uint8_t           buf[512];
    lanim_init(imgs);
    if (argc >= 4 && !strcmp(argv[1], "anim")) {
        int n = atoi(argv[2]), frames = atoi(argv[3]);
        for (int i = 0; i < frames; i++) {
            memcpy(buf, layer0_img, 512);
            lanim_play(buf, n, i * 4096 / (frames - 1));
            fwrite(buf, 1, 512, stdout);
        }
        return 0;
    }
    lanim_draw(buf, 0, 0, 12345); // a key was just pressed: seeds this idle period's picks
    for (uint32_t idle = 3000; idle < 64000; idle += 50) {
        memcpy(buf, layer0_img, 512);
        lanim_draw(buf, 0, idle, 12345 + idle);
        fwrite(buf, 1, 512, stdout);
    }
    return 0;
}
