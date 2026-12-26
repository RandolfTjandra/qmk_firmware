# Boot: retro POST screen that powers on into your logo

A tiny old-computer boot screen in a 3x5 font: an inverse "KB BIOS" header, RP2040 / 133 MHZ, a memory
count ticking up to 640K OK, KEYS / OLED / USB / LINK checks with dots then OK, a progress bar that stalls
and jumps with a percentage, then READY and a C> prompt with a blinking cursor. Then the picture collapses
like a CRT switching off (squash to a line, a dot, black). The ランドルフ logo powers on (dot, line, opens
past full height, springs back, a few rows wobble sideways) and holds. Then the logo switches off and it
reboots.

- **Typing:** every keypress jumps the boot ahead (about 220 ms each). Without typing a boot takes about
  13 s. At 90 WPM it takes about 3.5 s. The CRT effects and the 5 s logo hold always run at normal speed.
  At rest it freezes: the line being typed is finished at once and the cursor stays lit, so it rests on a
  tidy frame.
- **Render:** `render.py ../boot 16000 11000 3000`: a fast boot, the logo, a reboot at idle speed, then rest.
- **Art:** `art.py` writes the 44-glyph 3x5 font to `art.h` (96 x uint16). Lines are 8 characters on a
  4 px pitch.
- **Maths:** whole numbers only. The CRT squash merges rows together with integer scaling (a single
  division per row). One `snprintf` per frame for the counter and the percentage. That is fine on hardware,
  or swap in a tiny integer-to-text helper.
- **Still to improve:** 3x5 M/N/W and B/8 are close at this size, but they read fine in context. The squash
  frame halfway through switch-off is a dense blob for about 2 frames, which is intended but busy. Possible
  extra: a soft "beep" frame flash at READY, or keys during the logo hold could trigger an early reboot.
