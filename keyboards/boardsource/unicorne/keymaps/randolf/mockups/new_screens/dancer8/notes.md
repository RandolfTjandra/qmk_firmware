# Dancer, traced from video
Five dance clips traced frame by frame and chained: real outlines, no invented body. Stars, mist and dust; no moon.

- `roto.py <work folder>`: the CLIPS list holds each clip's file, frame order, speed, size, camera pushes and masks. Cuts her out with macOS Vision (`cutout.swift`, on this machine), shrinks to 32 px wide and writes roto.h. Dark lines separate hair from skin and clothes.
- Order: full-body clip, hoodie clip (start), group practice clip, heart-screen clip, first GIF (mirrored so its low pose follows on), hoodie clip (arms-up ending).
- `mattes.py`: hand-drawn masks that separate her from the dancers around her.
- `mattes.py` HAIR and GAPS: in the full-body clip her black hair is on a black stage, so the cutout dropped it in some frames and it popped in and out. Those frames have it drawn in by hand.
- The hoodie clip's middle (frames 13-30) is left out: too close, arms folded in a baggy top, no readable shape.
- Hands cut off by the top of a clip are finished with a simple drawn hand. A puff of dust marks each cut.
- In-between frames (`tween.swift`, `pose.swift`, `fixes.py`): the clips run at 8 to 20 frames a second; new frames bring them all to 20. Each limb swings on its joint between two real poses, then macOS Vision's optical flow corrects what's left. `flow={n}` in CLIPS turns the limb swing off after real frame n. Nothing is blended across the cuts.
- 264 frames (132 real or repeated from the clips, 132 made), 13.2 s, about 77 KB of flash. Typing plays it up to 25% faster; resting freezes it.
- `player.py` builds player.html. Render args: 18000 16500 1500. Not in the firmware, not timed on the RP2040.
- Source clips aren't stored here. Sharing the firmware publicly would need their owners' permission.
