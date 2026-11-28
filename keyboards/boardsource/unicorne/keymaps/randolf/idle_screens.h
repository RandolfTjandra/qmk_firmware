#pragma once
#include <stdbool.h>
#include <stdint.h>

// Right-screen idle screens. The right screen rotates through these (every hour, or when
// you type "kai"); the glitch effect and the ID-card swap run on top of whichever is shown.
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.

enum {
    IDLE_CHIIKAWA, // the katakana logo with a living Chiikawa face
    IDLE_ECHO,     // ランドルフ slides in with 80s echoes; a light sweeps over now and then
    IDLE_TRAIN,    // station departure board: ランドルフ / RANDOLF ticker, 急行, 11:26
    IDLE_SYNTH,    // synthwave: striped sun, scrolling grid, stars
    IDLE_NEON,     // neon-tube sign with a bad tube
    IDLE_RAIN,     // katakana rain that resolves into ランドルフ
    IDLE_HANKO,    // ランドルフ stamped as a seal, glitching apart and re-stamping
    IDLE_REACTIVE, // echo trail + level meter driven by your typing
    IDLE_SCREENS
};

#define IDLE_BUF_SIZE 512 // 128x32 raw OLED buffer

typedef struct {
    uint32_t t;    // ms since this screen was shown
    uint32_t idle; // ms since the last keypress (either half)
    uint8_t  wpm;  // current typing speed
    bool     key;  // a key was pressed since the previous frame
    bool     rest; // idle long enough that the screen should hold still (so it can time out)
} idle_in_t;

// Call once with the katakana logo (raw 512-byte buffer); its art is reused by most screens.
void idle_init(const uint8_t *logo);

// Draw a frame of `screen` into raw (512 bytes, right-screen orientation). Call it every
// frame (~50 ms) for the screen being shown; some screens keep state between frames.
void idle_render(uint8_t screen, const idle_in_t *in, uint8_t *raw);
