# Corne Choc Pro (wired, Standard, with OLEDs)

The Unicorne keymap on Keebart's Corne Choc Pro: same keys, animations, dances and now playing, built from the same files
(`keyboards/boardsource/unicorne/keymaps/randolf`). Builds, but **not tried on a real keyboard yet**.

    qmk compile -kb keebart/corne_choc_pro/standard -km randolf

or pick screens and build in the [screen picker](https://github.com/RandolfTjandra/screen-picker): the keyboards are at the top of the page.

- `keymap.json`: the keys. A copy of the Unicorne's, so change both.
- `idle_rotation.h`: which screens are on, and their order. This keyboard's own; the picker writes it.
- `choc_screen.c`: the 64x128 screens. The Unicorne's 32x128 pictures go in the middle.
- `choc_screens.h`, `own_screens.c`: screens only this keyboard has. `horizon/` and `famyliar/` come from Keebart/display-presets (MIT). `own_vi.c` has the VI sunset and the VI outline.

- `dances/`: 64x128 dances, put there by fan-cam's Export. `own_dances.h` says which song starts which, `fan-cam.json` which camera each one is. One with a side for each half (`dances/<name>/left` and `right`) fills both screens while its song plays. Build then makes two files, L and R, like on the Unicorne; the other dances stay on the right screen.

It's built for 16 MB of flash (`rules.mk` and `config.h`), so several dances can be on at once. **Check that on the real board first.**

Differences: no speaker, no encoders (the screens use their pins), and the lights start off.
The keyboard's own files and the SSD1312 support in `drivers/oled` come from github.com/Keebart/vial-qmk-keebart.
