# bounce — DVD-style ランドルフ

The ランドルフ logo as a small vertical name tag (five hand-drawn 7x7 kana in a rounded frame)
drifting round the screen like the old DVD screensaver. Each wall hit flips it between outline and
solid (a quick 2-frame dither, not a pop), lights the wall where it hit and knocks a few chips off.
When it lands exactly in a corner: white flash, a burst of sparks out of the corner, the tile
strobes, little stars twinkle around the screen and a boxed **CORNER!** banner blinks in on the
far side for ~2.5 s.

**Typing:** speeds it up a little (up to ~1.6x at 90 WPM). The path is fixed (speed doesn't change
where it goes), so corners still happen exactly.

**Corner engineering:** the tile is 11x51, so it travels 21 px across and 77 px down; it moves 2:3
(x:y), which makes an exact corner every 231 path units (~46 s idle, ~30 s while typing). It starts
52 units before a corner, so the preview shows a corner hit at frame 155 (7.75 s).

**At rest:** freezes where it is; sparks and banner are cleared.

**Render:** `render.py ../bounce 20000 14000 3000` ->
`bounce: 400 frames, avg lit 331/4096, frames changing while at rest: 0`.

**Could improve:** like a real billiard path, after a corner it retraces itself, so corners
alternate between just the two left corners (bottom-left / top-left). Could nudge the path after
each celebration so all four corners get visited. The banner hides the tile while it passes behind.
