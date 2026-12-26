# Candle

A single white candle on a dish. The flame is a smooth teardrop with a dark core around the wick. It flickers gently by itself, and now and then a thin curl of smoke rises off the tip. Over time the candle burns shorter, and wax runs slide down its sides and stay there.

**Typing:** works like breath on the flame. Each key pushes it, so faster typing makes it lean further to one side, flutter and shrink a little. It relaxes back once you stop, and a curl of smoke follows about a second after a burst of typing. Typing also makes the candle burn and drip a bit faster. At rest the flame stands straight and still, the smoke is gone and any half-formed drip finishes.

**Burn rate:** about 1 px every 9 s by itself, faster while typing, and it stops at a short stub (top row 100). A new drip starts about every 7 s, sooner while the flame is disturbed. The flame shape comes from per-row centre and width in 1/256 px, driven by a few slow sines, so it never looks like random noise.

**Render:** `render.py ../candle 20000 12000 4000` -> 400 frames, avg lit 724/4096, frames changing while at rest: 0

**Still to improve:** the body is a large, mostly lit block (~18% of pixels lit on average), so it may need a burn-in check. A dimmer, more dithered body is an easy change. When the candle reaches the stub it just stays there; it could gutter out and a new candle could fade in. In a hard lean the tip edge can look a little like a blade.
