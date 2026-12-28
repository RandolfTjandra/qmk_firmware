# Corne Choc Pro (wired, Standard, with OLEDs)

The Unicorne keymap on Keebart's Corne Choc Pro: same keys, animations, dances and now playing, built from the same files
(`keyboards/boardsource/unicorne/keymaps/randolf`). Builds, but **not tried on a real keyboard yet**.

    qmk compile -kb keebart/corne_choc_pro/standard -km randolf

or pick screens and build in the Unicorne keymap's `tools/screens.py`: the keyboards are at the top of the page.

- `keymap.json`: the keys. A copy of the Unicorne's, so change both.
- `idle_rotation.h`: which screens are on, and their order. This keyboard's own; the picker writes it.
- `choc_screen.c`: the 64x128 screens. The Unicorne's 32x128 pictures go in the middle.
- `choc_screens.h`, `own_screens.c`: screens only this keyboard has. `horizon/` and `famyliar/` come from Keebart/display-presets (MIT).

Differences: no speaker, no encoders (the screens use their pins), and the lights start off.
The keyboard's own files and the SSD1312 support in `drivers/oled` come from github.com/Keebart/vial-qmk-keebart.
