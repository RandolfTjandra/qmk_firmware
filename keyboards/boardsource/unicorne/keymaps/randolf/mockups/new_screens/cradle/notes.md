# cradle: Newton's cradle

Four shaded steel balls hang on long strings from a frame. The end balls take turns swinging out
and clicking back in, with a small spark at the seam on each hit. It always keeps the same
pendulum rhythm (1.2 s per full cycle); only how far the balls swing changes.

- Typing: each keypress adds energy, so the swing gets bigger, up to about 4 px at ~90 WPM
  (about 2 px at 40 WPM). When you stop, it loses energy and settles over about 10 s. It's still
  when the screen first appears and stays still at rest. A short burst of keys starts it swinging.
- Render: `render.py ../cradle 26000 9000 14000`
- Details: the balls are 5 px discs with the lower-right edge cut away as shade, which also keeps
  touching balls apart. Each ball's shadow is a notch in the top edge of the base. The swinging
  ball rises a little at the end of its arc (exaggerated so the swing reads at this size).
- Could still improve: the swing is at most 4 px because the screen is only 32 px wide (4 balls
  of 5 px plus the posts). The lift at the end of the arc is stylised, not true to the long
  strings. At very low energy the last 1 px swings look a little twitchy before it stops. The
  long empty stretch of string is deliberate, but the top half of the screen is quiet.
