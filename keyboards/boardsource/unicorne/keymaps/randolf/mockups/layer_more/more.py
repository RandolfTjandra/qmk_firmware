"""One page with every main-layer idle animation, from the firmware's own previews.
    ../../tools/.venv/bin/python ../../tools/preview/lanim_preview.py   (renders previews/lanim_*.gif)
    ../../tools/.venv/bin/python more.py                                (writes all.html here)
The ideas first tried here (liquid ... highlight) are now in layer_anim.c; decode was dropped
(too close to flap).
"""
from pathlib import Path
HERE = Path(__file__).resolve().parent
NUM = [('tumble', 'Tumble', '3D: floats up and turns around all three axes.'), ('odometer', 'Odometer', "Rolls through the other layers' numbers like a reel."),
       ('jump', 'Jump + flip', 'Crouches, leaps with a front flip, lands with a squash.'), ('tiles', 'Tile wave', '4x4 tiles flip over in a diagonal wave.'),
       ('printer', '3D printer', 'A scan wipes it away; a print head rebuilds it.'), ('rotate', 'Rotate 360', 'Spins flat once around.'),
       ('liquid', 'Liquid', 'Drains out of its outline, then fills back up with a sloshing surface.'),
       ('shadow', 'Long shadow', 'A dotted shadow swings once all the way around it.'),
       ('tv', 'Old TV', 'Collapses to a line, then a dot that fades; blinks back on with a bounce.'),
       ('pendulum', 'Pendulum', 'A string drops from above; it swings, settles, and the string goes back up.'),
       ('shred', 'Shredder', 'Two-row strips slide out sideways, alternating, then file back in.'),
       ('melt', 'Melt', 'Sags into drips and falls off the bottom of the screen, then drips back in from the top.')]
TITLE = [('wave', 'Wave', 'Letters hop one after another.'), ('retype', 'Retype', 'Deleted right to left with a block cursor, typed back in.'),
         ('flap', 'Flap', 'Departure board: each letter clatters through other letters.'), ('flip', 'Flip', 'Each letter turns over, dotted on its back.'),
         ('drop', 'Drop', 'Letters drop out of sight one by one, then fall back in and bounce.'),
         ('shuffle', 'Shuffle', 'Outer letters swap over the top, inner ones underneath; a beat, then back.'),
         ('marquee', 'Marquee', 'Scrolls off to the left and comes round again from the right.'),
         ('highlight', 'Highlight', 'A bar of inverse video sweeps across it and back.')]
fig = lambda n, t, d: f'<figure><img src="../../previews/lanim_{n}.gif"><figcaption><b>{t}</b><br>{d}</figcaption></figure>'
(HERE / 'all.html').write_text(
    '<!doctype html><meta charset="utf-8"><title>Idle animations</title><style>'
    'body{background:#111316;color:#e4e6ea;font:14px/1.4 -apple-system,sans-serif;margin:24px}'
    'main{display:flex;flex-wrap:wrap;gap:24px;margin-bottom:36px}figure{margin:0;width:140px}img{width:140px;border-radius:8px}'
    'figcaption{margin-top:8px;color:#9aa0aa}b{color:#e4e6ea}h3{margin:8px 0 12px;color:#c8ccd4}</style>'
    '<h2>Left screen: idle animations on main</h2><p>All in the firmware, rendered from its code (tools/preview/lanim_preview.py).</p>'
    '<h3>Number</h3><main>' + ''.join(fig(*x) for x in NUM) + '</main><h3>Title</h3><main>' + ''.join(fig(*x) for x in TITLE) + '</main>')
print('wrote all.html')
