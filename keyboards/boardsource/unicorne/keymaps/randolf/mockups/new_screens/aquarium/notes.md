# aquarium: a little fish tank

Four fish (classic, angelfish, minnow, round puffer) drift around a tall tank with swaying weeds,
a bubbler sending up bubbles that grow as they rise, and pebbles on the bottom. When a fish
changes direction it turns with a squash (it narrows to edge-on, then widens facing the other
way) instead of flipping all at once.

**Typing:** each keypress (at most about 3 a second) drops a food flake with a tiny splash at the
surface. The flake sinks slowly, the nearest fish dash over and eat it, and once the food is
gone they wander off again. The bubbler puffs faster while you type. At rest the tank freezes on
its last frame.

**Render:** `render.py ../aquarium 20000 12000 5000`

**Still to improve:** while feeding, several fish crowd the top and overlap, which looks a bit
busy. The 3-row minnow is hard to read. The edge-on turn frame breaks up a little on the bigger
fish. When idle, fish sometimes go behind the front weed and the lines cross.
