# Shishi-odoshi (bamboo deer-scarer)

A quiet garden corner: a bamboo pipe drips water into a pivoting bamboo tube. The tube tilts lower as it fills, then tips, pours into the stone basin (splash and ripples), swings back and knocks against the rock with a little camera shake and a fading "カン".

**Typing:** every keypress drops water into the tube, so typing fills it faster. At 60+ WPM the drops join into a thin stream and the tube tips every 2-3 s. When you stop, a bead forms at the spout and drips by itself about every 1.4 s (one tip about every 30 s). At rest everything stops with the tube resting at its current tilt and nothing falling.

**Render:** `render.py ../shishiodoshi 24000 16000 4000` -> 480 frames, avg lit 575/4096, frames changing while at rest: 0

**Still to improve:** the basin is a fairly plain stone-pot shape. The bamboo leaves don't move (a slow sway would look nice). When rest starts, any ripples or drops still in the air vanish in a single frame, and if a tip is under way the tube jumps straight back up. On hardware this happens once, just before the screen sleeps.
