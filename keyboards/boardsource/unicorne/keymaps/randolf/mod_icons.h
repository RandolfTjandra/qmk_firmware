#pragma once
#include <stdbool.h>
#include <stdint.h>

// Held-modifier icons for the left (master) screen, drawn under the layer title.
// Pure C (no QMK headers) so it can also be compiled on a desktop for previews.

// Grid position in the upright view (32 wide x 128 tall), matching tools/gen_layers.py.
#ifndef MOD_ICONS_TOP
#    define MOD_ICONS_TOP 90 // first row of the grid; the title ends at row 80
#endif
#ifndef MOD_ICONS_LEFT
#    define MOD_ICONS_LEFT 8 // centered like the layer number (XOFF = 4)
#endif

// Draws the icons for the held mods into a 512-byte raw OLED buffer.
// Grid follows the left home row: ctrl alt / shift gui.
void mod_icons_draw(uint8_t *buf, bool ctrl, bool alt, bool shift, bool gui);
