# window: rain on a night window

Raindrops sit on the glass and grow as more rain lands on them. Once a drop is heavy enough it runs down in a wobbly line, swallowing the drops in its way and leaving a dotted trail of tiny beads. Behind the glass are blurry city lights (dithered discs) and a skyline that glows softly above the roofs, with lit windows.

- Typing: makes it rain harder. More drops land, and they land bigger, so drops start running sooner and faster. Slanted rain streaks also show outside when you type fast. With no typing a light drizzle carries on.
- Rest: the drops and lights freeze where they are (0 frames change at rest).
- Render: `render.py ../window 20000 16000 2000`
- Maths: whole numbers only, positions in 1/16 px. 52 drops and 160 trail beads at most, about 1 KB of state. No art header: the skyline and lights come from small tables.
- Still to improve: the frame is busy. Small drops, trail beads, window lights and dither dots are all single pixels, so the trail and the rain streaks get lost. Fewer bokeh discs, or an emptier sky, would let the drops stand out more. The bokeh rims also look a bit like dotted rings.
