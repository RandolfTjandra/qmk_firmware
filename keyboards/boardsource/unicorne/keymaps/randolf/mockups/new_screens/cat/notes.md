# cat: a sleepy cat on a cushion

A simple outlined cat curled up asleep on a little cushion above the ランドルフ kana. It breathes
slowly (the back gently rises and falls) and flicks the tip of its tail now and then.

**Typing:** keypresses make an ear flick (at most about once every 0.6 s, so it doesn't twitch
all the time). About 1.2 s of fast typing (45+ WPM) wakes it: the head lifts, the chest and front
paws come up from behind it, and the eyes open slowly. It sits and watches, blinking now and
then. About 1.4 s after you stop it yawns (eyes squeeze shut, mouth opens wide, head tips back),
then lowers its head and goes back to sleep. At rest it holds the last sleeping frame, so nothing
jumps.

**Render:** `render.py ../cat 20000 12000 6000`

**Still to improve:** the head moves in whole pixels (7 steps over about a second), which is
smooth enough but not silky. The sitting-up chest is a bit boxy. The edge-on in-between frames
are fine at 20 fps. You could add a slow "z" while it sleeps, but I left it out to keep it calm.
