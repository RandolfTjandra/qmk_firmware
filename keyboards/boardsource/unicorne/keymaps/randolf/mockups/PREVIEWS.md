# How to design and preview OLED animations for this keymap

Everything here is relative to the keymap folder,
`keyboards/boardsource/unicorne/keymaps/randolf`. Read `readme.md` ("OLED screens") too.

## The screens
- Split Boardsource Unicorne, RP2040, two 128x32 1-bit OLEDs **mounted sideways**. Design in
  the **seated view: 32 px wide x 128 px tall**.
- Right screen (idle screens): seated (row r, col c) = panel (x = r, y = 31 - c).
- Left screen (layers, master/USB side): seated (r, c) = panel (x = 127 - r, y = c).
- Raw panel buffer: 512 bytes, `buf[(y / 8) * 128 + x]`, bit `y % 8`.
- Most code draws on an upright canvas instead: `uint32_t cv[128]`, one word per seated row,
  bit c = column c, then converts to the panel buffer.
- Frames are 50 ms (20 fps).

## Hard rules
- **No FPU on the RP2040.** Whole-number / fixed-point maths per pixel. A few floats per
  frame (per particle) is OK; per-pixel float or sqrt makes it lag badly on hardware
  (this already happened once: the ripple screen).
- **Hold still when `in->rest` is true** (idle long enough). Any pixel change re-arms the
  OLED timeout, so a screen that keeps moving never lets the display sleep.
- Art is precomputed bitmaps in a generated header; keep flash use modest. Check size with
  `qmk compile -kb boardsource/unicorne -km randolf` (run from the qmk_firmware root).
- Never hand-edit generated arrays (layer images in `keyboards/boardsource/lib/oled.h` come
  from `tools/gen_layers.py`; idle art from `tools/gen_idle_art.py`).

## The loop I use
1. **Prototype in its own folder** `mockups/<idea>/` (see `mockups/camgirl/` as a template):
   - `art.py` / `*_gen.py`: Python + Pillow draws sprites (shapes, fonts, thresholded to
     1-bit) and writes `art.h` (C arrays) plus `art.png`, a zoomed check sheet.
   - `cg.c` (or `<idea>.c`): the animation in plain C, `render(uint32_t t_ms)` fills `cv[]`.
     Write it the way it will live in firmware: integer maths, no QMK headers.
   - `main.c`: a tiny desktop driver; loops t = 0..loop in 50 ms steps and writes the frames
     to stdout.
   - `render.py`: compiles with `cc -std=c11 -O2 -Wall -fsanitize=address,undefined`, runs it,
     and turns the frames into `<idea>.gif` (5x pixels: lit (215,235,255), off (14,16,22),
     bezel (40,42,48)) plus `sheet.png`, a contact sheet of every Nth frame.
   - `<idea>.html`: the GIF big plus at real seated size, with a short beat list.
2. **Look at your own frames.** Open `sheet.png` (and single frames) as images and
   critique them: readability at 32 px wide, smooth motion, nothing ugly mid-tween. Iterate
   until it's good before showing anyone.
3. **Port into the firmware** only when asked:
   - right-screen idle screens: a new section in `idle_screens.c`, an `IDLE_*` enum entry
     with a comment in `idle_screens.h`, a case in the dispatch, and an entry in
     `idle_rotation.h`. `idle_render(screen, const idle_in_t *in, raw)` gets t, idle, wpm,
     key, rest, etc.
   - main-layer idle animations: `layer_anim.c`.
4. **Preview from the real firmware code** (this is what proves it works):
   - `tools/.venv/bin/python -I tools/preview/render.py IDLE_NAME`: compiles
     `tools/preview/harness.c` with `idle_screens.c`, simulates typing then stopping, and
     writes `previews/NN_name.gif`. Add timing to `RUNS` there if it needs a longer run.
   - `tools/.venv/bin/python -I tools/preview/lanim_preview.py`: layer animations.
   - `tools/preview/burnin_audit.py`: how much each screen lights the same pixels.
   - `tools/.venv/bin/python tools/screens.py`: the screen picker page (localhost:8765).
   - Pillow lives in `tools/.venv`; use that Python.
5. **Build** with `qmk compile -kb boardsource/unicorne -km randolf`. The owner flashes it
   themselves. Don't commit or push unless asked.

## Taste notes from the owner
- Smooth, polished motion matters; janky or creepy characters get rejected.
- The owner often reviews on a phone, so the HTML page should look fine at phone width.
- Compare pages that put options side by side (`mockups/*/compare.html`,
  `mockups/all_screens/all_screens.html`) work well for picking.
