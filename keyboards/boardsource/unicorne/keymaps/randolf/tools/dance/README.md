# Dance: video to keyboard silhouette

Give it a dance video and it cuts the dancers out, draws up a camera path across the stage, and shows what a 32 x 128 screen would display. A page puts the camera's box and path over the video, so you can comment on the framing and change it until it's right.

Needs macOS 14 or later (the cutouts use Apple's Vision), Xcode's command line tools, and ffmpeg.

```sh
cd tools/dance
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt     # once
.venv/bin/python dance.py new my-dance ~/Movies/video.mp4 --start 2.5 --seconds 60
open ../../dances/my-dance/out/camera.html
```

Works best with a camera that doesn't move, a plain background and the whole body in view. `--crop X,Y,W,H` (video pixels) cuts away ceiling and floor so the dancers fill more of the height.

## Steering the camera

1. On `camera.html`, pause where something's off and add a comment. **Copy all** gives a list with times and frame numbers.
2. Edit `dances/my-dance/shots_first.py`: who to follow (`FOLLOW`) and how close (`LENS`). `out/sheet*.jpg` has a picture for every second with a ruler for the positions. The first one is automatic: it goes to whoever moves the most.
3. `dance.py build my-dance first`, then refresh the page.

For another take, add `shots_balanced.py` (it can import from `shots_first` and change a few stretches). Every version gets a tab on the camera page and a screen on `compare.html`, where you can step through frames and pick bad ones. `dance.py keep my-dance first before-comments` puts a copy of a path in `kept/` before you change it.

`build` also lists moments when somebody else is moving more than the dancer in view, nearly blank frames, heads cut off, fast pans, and the space it takes.

What has worked:

- No jump cuts. Silhouettes look alike, so a cut reads as a glitch. `QUICK = True` makes every change of person one quick pan, pulling back if it would cross empty floor.
- Follow the action. Equal time for everyone comes second.
- Leave room for arms. `ARMS = .36` eases a close-up back when they'd be cut off.

## Settings

`project.json`: `skin` draws bare skin black with an outline (off = solid silhouettes). `fill_gaps` recovers missed limbs and clothes, but only against a plain light grey wall. `height_range` is how tall a dancer can be on the 400-pixel stage. `compare` adds other `dance.h` files to the comparison page. `fixes_VERSION.json` can hold single corrections: `[{"from": 12, "to": 14, "x": 300, "width": 90}]`. A `touchup.py` with `touch_up(frame, matte)` can repair frames by hand.

`work/` (pictures and cutouts) and `out/` are made by the tool and not committed; a three-minute video needs about 1.5 GB. `build` needs `work/`.

## On the keyboard

`out/dance_VERSION.h` and `scene.c` are what the screen needs. The scene uses whole numbers only and holds still at rest. A minute takes roughly 0.45 MB of flash.
