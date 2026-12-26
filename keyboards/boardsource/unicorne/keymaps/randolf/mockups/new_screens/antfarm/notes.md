# Ant farm: your name dug out in sand

Sand between two panes of glass, with a lid, a little sprout and a hole in the ground. While you type, a
digger ant digs tunnels and two carrier ants haul the sand up to a hill that grows beside the hole. The
tunnels follow a hidden plan, so over the session ランドルフ appears as dark tunnels in the sand.

- **Typing:** each keypress lets the digger dig a bit further (about 2.5 cells per key, at most 1 to 2 cells
  per frame). Ants walk faster the faster you type. When you stop, the carriers finish their trips at a
  slower pace and then wander over the hill. Once the name is finished the digger walks around the tunnels.
  At rest everything stops in place. The farm starts again from empty each time the screen comes round.
- **Render:** `render.py ../antfarm 24000 21000 1500`. The name is finished at about 18 to 19 s of steady
  90 WPM typing (about 340 tunnel cells).
- **How it works:** `art.py` reads the logo and keeps only the kana (rows 32 and below). It joins the letter
  pieces with short tunnels (cheap if they run up and down, expensive if they run sideways, so ル doesn't turn
  into a box), and works out a dig order that clears the full width of a tunnel before moving on. It writes
  `art.h`: about 340 cells, 1.4 KB. The joining tunnels are dug but never drawn: they run "behind the
  sand", and an ant inside one shows as a moving dark gap. That keeps the name clean. I made ド's dakuten
  2 px wide, because 1 px ticks vanish in dithered sand.
- **Maths:** whole numbers only. The tunnel paths follow a parent tree (a short loop per step), plus one
  linear search over the dug cells when the digger walks back to the face.
- **Still to improve:** the checkerboard sand lights about 44% of the screen (avg lit ~1840/4096), much
  more than most screens. A sparser sand loses the contrast of the 2 px letters. The ants are only 3x2 px
  blobs with flickering legs: readable while they move, plain when still. The hill is a simple 45° sandpile.
  At real typing speeds the name takes about 140 keypresses, so you might want slower digging on the
  keyboard (DIGK).
