# ecg — heart monitor

A hospital-style heart monitor: a PQRST trace runs down the screen under a heart icon and a BPM
readout. The heart thumps on every beat and the number updates beat by beat.

**Typing:** your WPM sets the heart rate (about 64 BPM + 0.9 x WPM, capped at 150; ~144 BPM at
90 WPM). Stop typing and the rate sinks toward ~35 BPM, then after ~4 s the last beat passes and
it flatlines (hollow heart, 0 BPM, one long straight line). The first key while flatlined fires a
defibrillator jolt: the screen flashes white for two frames, a lightning bolt replaces the heart,
the trace shakes and draws a big shock spike, then the heartbeat restarts. The screen starts
flatlined, so the preview opens with a jolt at 1 s.

**At rest:** the flatline (still, nothing changes). It also stops scrolling outright when `rest` is set.

**Render:** `render.py ../ecg 22000 11000 8500` (long idle tail so the decay, flatline and
still frame all show) -> `ecg: 440 frames, avg lit 344/4096, frames changing while at rest: 0`.

**Notes / could improve:** the trace scrolls 2 rows per frame (25 ms of signal per row); the beat
uses two hand-tuned per-row templates (a roomy one below ~80 BPM, a compact one above) so the R
spike always lands on whole rows. Could add a faint fixed grid, or a short "beep" tick mark beside
each R wave; the BPM digits could roll instead of jumping.
