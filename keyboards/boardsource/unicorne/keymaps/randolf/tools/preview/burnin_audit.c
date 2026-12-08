// Burn-in audit: how long each OLED pixel stays lit, per screen, during non-stop typing.
// Runs every right-screen idle screen (real idle_screens.c) and every left layer screen (real
// layer images + WPM graph), with and without the pixel orbit (real burnin.c).
// Built and run by tools/preview/burnin_audit.py; writes binary duty maps to stdout:
//   for each screen: name (32 bytes), 4096 x uint16 duty without orbit, 4096 x uint16 with (per mille)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "idle_screens.h"
#include "randolf_logo_katakana.h"
#include "burnin.h"
#include "wpm_graph.h"
#include "lib/oled.h"

#define FRAMES (2 * 2 * (2 * 25 - 2) * BURNIN_STEP_MS / 100) // two full orbits (50 ms frames)

static uint32_t plain[4096], orbited[4096];

static void count(const uint8_t *raw, uint32_t *acc) {
    for (int i = 0; i < 4096; i++) {
        int x = i % 128, y = i / 128;
        if (raw[(y >> 3) * 128 + x] >> (y & 7) & 1) acc[i]++;
    }
}

static void emit(const char *name, int frames) {
    char n[32] = {0};
    strncpy(n, name, 31);
    fwrite(n, 1, 32, stdout);
    uint16_t d[4096];
    for (int i = 0; i < 4096; i++) d[i] = (uint16_t)(plain[i] * 1000ull / frames);
    fwrite(d, 2, 4096, stdout);
    for (int i = 0; i < 4096; i++) d[i] = (uint16_t)(orbited[i] * 1000ull / frames);
    fwrite(d, 2, 4096, stdout);
}

static unsigned seed = 7;
static int      typing_wpm(int f) { return 40 + (f / 400) % 4 * 20; } // 40..100 wpm, changing every 20 s
static int      key_now(int f) {
    seed = seed * 1103515245 + 12345;
    return (int)((seed >> 16) % 100) < typing_wpm(f) / 2;
}

int main(void) {
    idle_init((const uint8_t *)randolf_logo_katakana);
    uint8_t raw[512];
    for (int s = 0; s < IDLE_SCREENS; s++) { // right screens
        memset(plain, 0, sizeof(plain)), memset(orbited, 0, sizeof(orbited));
        burnin_t orbit = {0};
        idle_seed(7 + s);
        idle_resume((uint8_t)s);
        for (int f = 0; f < FRAMES; f++) {
            uint32_t  t  = (uint32_t)f * 50;
            idle_in_t in = {.t = t, .idle = 200, .wpm = (uint8_t)typing_wpm(f), .key = key_now(f), .rest = false};
            idle_render((uint8_t)s, &in, raw);
            if (idle_wants_card((uint8_t)s)) idle_resume((uint8_t)s); // ignore the ID card here
            count(raw, plain);
            burnin_update(&orbit, t, true);
            burnin_apply(&orbit, raw);
            count(raw, orbited);
        }
        char name[32];
        snprintf(name, sizeof(name), "R%02d", s);
        emit(name, FRAMES);
    }
    const char *layers[] = {layer0_img, layer1_img, layer2_img, layer3_img, layer4_img};
    for (int l = 0; l < 5; l++) { // left layer screens with the WPM graph running
        memset(plain, 0, sizeof(plain)), memset(orbited, 0, sizeof(orbited));
        burnin_t orbit = {0};
        for (int f = 0; f < FRAMES; f++) {
            uint32_t t = (uint32_t)f * 50;
            if (f % 20 == 0) wpm_graph_push((uint8_t)(typing_wpm(f) + (int)(seed >> 20) % 15));
            key_now(f);
            memcpy(raw, layers[l], 512);
            wpm_graph_draw(raw);
            count(raw, plain);
            burnin_update(&orbit, t, true);
            burnin_apply(&orbit, raw);
            count(raw, orbited);
        }
        char name[32];
        snprintf(name, sizeof(name), "L%d", l);
        emit(name, FRAMES);
    }
    return 0;
}
