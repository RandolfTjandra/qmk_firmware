#pragma once
#include <stdbool.h>
#include <stdint.h>

// Boot animation for Kai (開, "open"): the gate 門 appears with its doors shut, the doors
// slide apart to show 开, and the frame closes back around it to make 開. Then "Kai" (in
// Brush Script) rises from the bottom leaving 80s-style echoes, lands under 開, a light
// sweeps over the screen, and the camera zooms in past the name as the normal screen
// arrives from the horizon.
// With KAI_BOOT_BRUSH defined, 開 is instead written stroke by stroke in its real stroke
// order (the same ending follows). This is the default; for the gate: qmk compile ... -e KAI_BOOT=gate
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.

#define KAI_BOOT_BUF_SIZE 512 // 128x32 raw OLED buffer

// Total length of the animation, in ms.
uint32_t kai_boot_length(void);

// Writes the frame at `elapsed` ms into buf (512 bytes). dest is the normal screen it
// dissolves into at the end. flipped picks the panel orientation: false for a screen where
// upright (row r, col c) = panel (x = r, y = 31 - c), true for (x = 127 - r, y = c).
// Returns false once the animation is over (buf is then left untouched).
bool kai_boot_render(uint8_t *buf, const uint8_t *dest, uint32_t elapsed, bool flipped);
