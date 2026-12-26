# shooter: typing plays a tiny space shooter

A 4x4 formation of original bug sprites (boss, moth, bee, each with a 2-frame wing flap) sways at
the top, and a little ship at the bottom glides under a target and shoots up at it. Hit bugs burst
into a small pixel spark; the top-row bosses take two hits (they turn hollow after the first).
Bugs sometimes peel off in a looping dive, weave down past the ship, then drop back into their slot
from the top. Clear the wave and "WAVE n" blinks, then a new formation flies in as two mirrored
streams curving up into place. The score sits at the top in a 3x5 font and ticks upward.

**Typing:** every keypress is one shot, so typing fast means rapid fire. The ship eases to the
target with a damped spring, aims ahead of the target's sway or dive path, and doesn't waste
shots on a column already covered by bullets on the way up. Dives only happen while you type,
and the stars scroll faster as WPM goes up.
**Stopping:** about 1 s after the last key, dives and fly-ins speed up to finish. From 1.5 s the sway
eases to centre and the wings stop. If the formation is less than half full, the empty slots
fill back in, so the pose at rest is a tidy, nearly full formation with the ship centred. At rest
nothing moves (render check: 0 frames changing). If rest arrives mid-action, it snaps to that
pose as a fallback.

**Render args:** defaults (`16000 11000 3000`). `22000 17000 3000` shows more of wave 2, but the
sheet only covers the first ~17 s.

**Could still improve:**
- In the fly-in, two bugs from the same stream sometimes overlap for a frame or two at the bottom
  of the U-turn.
- Shots in flight and the 1 px stars can look a bit alike in stills. In motion they read fine.
- The sprites are parsed from inline strings each frame. For firmware, turn them into `uint8_t`
  row bitmaps.
- A firmware port needs per-frame state (16 aliens, 6 shots, 6 bursts, about 200 bytes) and
  integer maths only. Nothing per pixel is expensive.
