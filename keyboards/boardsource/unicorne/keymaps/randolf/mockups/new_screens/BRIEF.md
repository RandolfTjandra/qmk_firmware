# Brief for each new right-screen idea

Folder: `keyboards/boardsource/unicorne/keymaps/randolf/mockups/new_screens/` (call it NS).
Read `../PREVIEWS.md` first (hardware rules), then `common/kit.h`, `common/main.c`, `common/render.py`.

## Your job, per idea
1. Make `NS/<idea>/scene.c` defining `static void scene(const in_t *in)` that draws one frame
   into `cv[]` (already cleared to 0 each frame). Seated view: **32 wide x 128 tall, 1-bit**,
   `cv[r]` bit c = column c. Helpers in kit.h: px/unpx/getpx, line, isin/icos (0..1023 = a turn,
   returns -256..256), hash, ease, bayer/dither_mask, sh, and `logo[]` (the owner's ランドルフ
   katakana logo with a small Chiikawa face at rows 2..30, the kana at rows ~34..125). Static
   state between frames is fine (the firmware calls it every 50 ms in order).
   Optional: an `art.py` (Pillow, run with `../../../tools/.venv/bin/python -I`) that writes an
   `art.h` of `uint32_t` row bitmaps you `#include "art.h"` from scene.c. Pixel art can also be
   written inline as strings converted at build time by a script; just keep it in the folder.
2. Render: from NS/common run
   `../../../tools/.venv/bin/python -I render.py ../<idea> [total_ms stop_typing_ms rest_after_ms]`
   (defaults 16000 11000 3000: typing ramps up 1-4 s to ~90 WPM, eases off, stops at 11 s,
   `in->rest` goes true 3 s later). Pick timings that show the idea well (e.g. a long calm loop
   can use 20000 18000 1500). It writes `<idea>.gif`, `sheet.png` and prints a line.
3. **Look at `sheet.png`** with the Read tool (and crop single frames if needed) and critique it
   honestly: does it read at 32 px wide? Is the motion smooth (no popping, proper easing)? Is it
   appealing, not janky? Iterate several times until it's genuinely good. The owner just
   rejected a batch of mediocre screens; quality beats quantity.
4. Must hold:
   - Whole-number maths only per pixel (RP2040, no FPU). No float, no sqrt in per-pixel loops;
     a few float ops per frame is tolerated but prefer fixed point.
   - When `in->rest` is true, the frame must stop changing (render.py prints "frames changing
     while at rest: N"; N must be 0). Settle into a nice still pose.
   - Typing-reactive ideas use `in->key`/`in->nkeys`/`in->wpm`; ambient ones may still react
     lightly. Every idea should look alive while typing and calm when not.
   - Keep art small (a few KB at most).
   - No copyrighted characters, logos or exact recreations of existing games; original art.
5. Write `NS/<idea>/notes.md`: one-line title, a 1-2 sentence description written for the owner
   (plain words), how typing affects it, the render args you used, and anything you'd still
   improve.

Do not edit anything outside your idea folders. Do not touch the firmware, do not build with
qmk, do not commit. Don't edit `common/` (if you need a helper, put it in your scene.c).
Final reply: for each idea, the folder, the render line printed, and your honest 1-line verdict.
