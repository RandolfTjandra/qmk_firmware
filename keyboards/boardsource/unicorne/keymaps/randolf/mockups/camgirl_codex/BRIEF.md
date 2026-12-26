# Brief: "camera girl" idle screen, take 2

An earlier attempt is in `../camgirl/` (read `cg.c`, `art.py`, `face_gen.py`, `camgirl.html`,
and look at `camgirl.gif` / `sheet.png`). The owner's verdict: the girl is poorly animated and a
little horrific. Do not polish that one; make your own version from scratch in this folder.

## What it should be
The screen is a handheld camcorder viewfinder. An anime girl walks up toward the camera, coming
closer and closer, and as she gets close she is **saying something we can't hear**: her mouth
moves naturally in speech (no subtitles, no text). It should feel like real anime: smooth,
appealing, with proper in-betweens, easing, follow-through and secondary motion (hair, twin
tails, ribbon), natural blinks and head tilts. Cute, not creepy: good proportions, big clear
eyes, a clean readable face at every size. Loop length is up to you (10–20 s is fine); it
should loop cleanly.

## Hard constraints (real hardware)
- Right OLED of a split QMK keyboard (RP2040). Seated view: **32 px wide x 128 px tall,
  1-bit** (lit/unlit). Every frame must read at that size.
- **No FPU** on the RP2040: whole-number math only in the C code (fixed point is fine).
  Precomputed bitmaps are fine; keep flash use reasonable (aim for under ~40 KB of art).
- Frame step is 50 ms (20 fps). Smoothness has to come from that.
- Same desktop interface as `../camgirl/`: a `cg.c` exposing `cg_render(uint32_t t_ms)` that
  fills `static uint32_t cv[128]` (row r, bit c = column c). Copy `../camgirl/main.c` and
  `../camgirl/render.py` as your driver, and build art with `../../tools/.venv/bin/python`
  (Pillow is installed there).

## Deliverables (all in this folder)
- `cg.c` + any generated art header, plus the scripts that make the art.
- `camgirl.gif` (run `render.py`), a contact sheet `sheet.png`, and a small `camgirl.html`
  that shows the GIF big and at real seated size, with a short beat list.
- Check your own frames (look at the sheet) and iterate until the motion is smooth and she
  looks good. Do not edit anything outside this folder, do not touch the firmware, and do
  not commit.
