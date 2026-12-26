# pendulum: pendulum wave

Fourteen pendulums hang from one hook, seen end-on: the shortest at the top, the longest at the
bottom, each swinging a little faster than the one below it. Released together they start in a
straight line, then roll into travelling waves and S-shaped snakes, split into alternating groups,
and line back up every 60 s (the classic pendulum-wave demo).

- Typing: runs the clock up to ~1.6x faster at high WPM. About 8 s after your last key the
  swing dies away over ~5 s until they all hang straight down (still). The next keypress
  releases them all from the same side again, so each typing session starts from a clean line.
- Render: `render.py ../pendulum 34000 14000 16000`
- Maths: bob i makes (36 + 13 - i) swings per 60 s cycle. Its phase is the whole number
  `k * tau * 1024 / 60000` (uint32, fits), then `icos`. No floats.
- Details: 4x4 round bobs, a short string stub above each pointing back at the hook, and a
  faint two-frame trail.
- Could still improve: full strings were tried, both solid and dotted, but 14 strings from one
  hook turned the top into a noisy wedge at 32 px wide. So only stubs are drawn, and there's a
  gap between the hook and the top bob. In the middle of the cycle (around 15 to 45 s) the bobs
  look scattered in a still frame. In motion it still reads as waves, but it's less striking than
  the start and end.
