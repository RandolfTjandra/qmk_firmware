# WANNABE with a directed camera
`camera.html` shows the whole stage, the camera's box and path, and the keyboard picture; comments are kept in the browser and copied out by hand.

Change who is followed or how close in `shots.py` (or one-off corrections in `fixes.json`, see `camera.py`), then, with `$W` = the dancer11 work folder (`masks.cache`, `stage/`; see `../dancer11/notes.md` to rebuild it) and its Python:

    python camera.py $W && python render.py $W && python screen.py      # first version
    python camera.py $W balanced && python render.py $W balanced && python screen.py balanced
    python screen.py chatgpt && python page.py

`camera.json` is the only camera data: the box on the page and `frames.bin` (the keyboard picture) both come from it. `screen.py` writes `dance*.h` in the keymap's format and runs the keymap's own scene with it. Not in the keymap yet.
`shots_balanced.py` shares the time out evenly and moves between people with one quick pan (no jump cuts: they look like a glitch). `compare.html` puts the keymap's current one, the first version and the balanced one side by side; `camera.html` has a tab for each path.
`cutouts.mp4` (style: clothes white, skin black) and `footage.mp4` are the stage area, 760 x 400 at 20 fps, frame for frame.
`kept/` has both camera paths from before the first round of comments.
Balanced only: `ARMS` in `shots_balanced.py` caps how far the camera eases back when `reach.py` finds her arms cut off; `kept/*_closer*` is the path before that.
Moved: the reusable tool is in `tools/dance`, and WANNABE is `dances/wannabe`. Nothing here is updated any more.
