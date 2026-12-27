# Dance: video to keyboard silhouette

Give it a dance video and it cuts the dancers out, draws up a camera path across the stage, and shows what a 32 x 128 screen would display. A page puts the camera's box and path over the video, so you can comment on the framing and change it until it's right.

Needs macOS 14 or later (the cutouts use Apple's Vision), Xcode's command line tools, and ffmpeg.

```sh
cd tools/dance
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt     # once
.venv/bin/python dance.py new my-dance ~/Movies/video.mp4 --start 2.5 --seconds 60
open ../../dances/my-dance/out/camera.html
```

`new` copies the video into `dances/my-dance/video/`, so everything about a dance is in one folder.

Works best with a camera that doesn't move, a plain background and the whole body in view. `--crop X,Y,W,H` (video pixels) cuts away ceiling and floor so the dancers fill more of the height.

The pages play the real video and the cutouts. **Music** turns the sound on; it starts off. (`dance.py sound my-dance` adds it to a dance made before this.)

## Steering the camera

1. On `camera.html`, pause where something's off and add a comment. **Copy all** gives a list with times and frame numbers.
2. Edit `dances/my-dance/shots_first.py`: who to follow (`FOLLOW`) and how close (`LENS`). `out/sheet*.jpg` has a picture for every second with a ruler for the positions. The first one is automatic: it goes to whoever moves the most.
3. `dance.py build my-dance first`, then refresh the page.

For another take, add `shots_balanced.py` (it can import from `shots_first` and change a few stretches). Every version gets a tab on the camera page and a screen on `compare.html`, where you can step through frames and pick bad ones. `dance.py keep my-dance first before-comments` puts a copy of a path in `kept/` before you change it.

`build` also lists moments when somebody else is moving more than the dancer in view, nearly blank frames, heads cut off, fast pans, and the space it takes.

What has worked:

- No jump cuts, unless the video itself cuts. Silhouettes look alike, so a cut reads as a glitch. `QUICK = True` makes every change of person one quick pan, pulling back if it would cross empty floor.
- Follow the action. Equal time for everyone comes second.
- Leave room for arms. `ARMS = .36` eases a close-up back when they'd be cut off.

## Full-size cutouts

The cutouts `new` makes are only as tall as the 400-pixel stage. For better ones, made from the video at its own size and usable for anything else later:

```sh
dance.py source my-dance        # which video frame, and which part of it, every stage frame is
dance.py cutouts my-dance       # everybody, in every frame of the video. Carries on where it stopped
dance.py keyboard my-dance      # the keyboard's screens from them, with the camera paths there are
dance.py against my-dance       # how those differ from the screens in out/, with pictures of the biggest changes
dance.py report my-dance 1200   # a page with every step, for one frame
```

Each step has its own folder in `dances/my-dance/`:

- `source.json` ties the stage to the video. It is measured from the pictures, so it also holds for a video that was cut or cropped first. If the stage came from another file or doesn't start at the beginning, say so in `project.json`: `"source": {"where": "video/original.mkv", "start": 8.8}`.
- `cutouts/` has one lossless grey picture for every video frame, and everybody's joints. A first look finds who is where, then everybody is cut out again from close by with more contrast. Three minutes take 150 to 400 MB, and 15 to 45 minutes to make on an M1. `cutouts.py` has `Cutouts(source).masks(a, b)` for reading them. Not committed.
- `paths/VERSION.json` is a camera path in video pixels and seconds. `build` writes it. It knows nothing about the keyboard but the shape of its window.
- `keyboard/` is what the keyboard needs: the small stage and the `dance_VERSION.h` files. It leaves `work/` and `out/` alone. Not committed.

`"repairs"` in `project.json` lists the repairs that still run on these cutouts. Start with none: with better cutouts, `"room"` changed little and `"bones"` did more harm than good. `"still"` only removes things on the floor. `"fill"` puts back people whose joints were found but who weren't cut out, and `"followed"` does so for whoever a camera is on; both help in dark videos. A `keyboard_extra.py` with `extra(project, source, masks)` can change the small cutouts by hand, to leave out backup dancers for example.

The camera is still planned on the small stage, so a new dance needs `new` first.

## Settings

Clothes are white and bare skin is black with an outline. The skin colour is learned from the video, from the dancers' faces, and again every few seconds as the light changes (`skin.py`; delete `work/skin.npy` to learn it again). In `project.json`, `"skin": "warm"` uses fixed colours for ordinary light instead, and `false` gives solid silhouettes. `fill_gaps` recovers missed limbs and clothes, but only against a plain light grey wall. `height_range` is how tall a dancer can be on the 400-pixel stage. `compare` adds other `dance.h` files to the comparison page. `fixes_VERSION.json` can hold single corrections: `[{"from": 12, "to": 14, "x": 300, "width": 90}]`. A `touchup.py` with `touch_up(frame, matte)` can repair frames by hand.

`video/` is not committed. `work/` (pictures and cutouts) and `out/` are made by the tool and not committed either; a three-minute video needs about 1.5 GB. `build` needs `work/`.

### Clothes the colour of the wall

`dance.py sharp my-dance`, after `fill`, cuts everybody out again from the video itself, close up and with more contrast. The first cutouts come from a stage only 400 pixels high, where a white top on a white curtain disappears. It takes about a minute for every 15 seconds of a 4K video. Run `bones` again afterwards if the dance uses it. The cutouts before it are kept in `work/masks_stage.cache`.

With versions, `dance.py sharp my-dance first`, it only cuts out the people those cameras are on and who are missing, into `work/masks_members.cache`. Put `MASKS = 'masks_members.cache'` in their shots files to use it.

### High heels

`"shoes": "heels"` in `project.json`, for black shoes on a lighter floor. A heel is thinner than a keyboard pixel, so it disappears when the picture shrinks. This finds the shoes near everybody's ankles, makes them solid, takes the floor's reflection away, and draws each heel seen from the side as a line one keyboard pixel wide.

### Videos whose camera never moves

- `dance.py fill my-dance`, then `dance.py room my-dance`: works out what the empty room looks like and checks every cutout against it. It puts back hands, hair, shoes and whole people that were missed, and takes out bits of wall or window that stuck to somebody. The first cutouts are kept in `work/masks_first.cache`.
- `"bare": {"A": "face hands", "B": "face hands forearms waist"}` says where each dancer has bare skin, for clothes or hair of nearly the same colour. It needs `dance.py members` first.
- `dance.py bones my-dance`, after `room`: fills torsos and legs in from the joints, for white clothes on a white wall and legs that blur away when they move. `"still": [[x, y, w, h]]` (stage pixels) names spots with things on the floor that stick to feet. `"legs": "bare"` counts legs as skin whatever the light does to their colour. The cutouts from before are kept in `work/masks_bones.cache`.

### Videos whose camera moves, or cuts

- `"track": true` follows each dancer by their joints in every frame, so the marks in `FOLLOW` only have to say who, about once a second. Give group shots a letter and list it in `GROUPS`.
- `"source_cuts": [1910]` lists the frames where the video itself cuts, so nothing is smoothed across them. `size_window` (such as `[8, 7]`) follows zooming in and out faster, and `follow_window` does the same sideways.
- `dance.py fill my-dance` cuts out again anyone the first pass missed; it tends to skip someone when there are many people.
- For a video cut together from many shots, put `EDIT = True` in the shots file and every cut in `source_cuts`. Each shot is framed by itself (the whole body, or from the head down to the edge of the picture) and the screen cuts where the video does. `WIDTH = {262: 210}` sets the width of the shot that starts at frame 262. `dances/abracadabra` is an example; its `prep.py` evens out the lighting and crops the shots first.
- `"even_light": true` looks for skin as if the stage lights were always up, so faces don't blink when they dim. `"skin_places": true` only looks where the joints say skin can be, which keeps blonde hair, belts and shiny leather out of it.
- Extra dancers have to be painted out per video. `dances/how-you-like-that/leads.py` does it by the colour of their tops, and is a starting point.
- For a camera that stays on one member, first name everybody in `who` and get `shots_balanced.py` right. `dance.py members my-dance` then finds each of them in every frame by what they wear (`--fill` also cuts out anyone the cutouts miss, for these cameras only). A version is two lines: `from members import shots` and `globals().update(shots(__file__, 'A'))`. `"labels": {"VERSION": "Name"}` in `project.json` names the tabs and sets their order. With backup dancers around, a project can correct the result in `members_extra.py`.

## In the screen picker

`"screens": {"IDLE_MYDANCE": "balanced"}` in `project.json` says which version a screen shows. The screen's big preview in `tools/screens.py` then links to these pages, and they link back. The picker serves them, so there's nothing else to start.

## On the keyboard

`out/dance_VERSION.h` and `scene.c` are what the screen needs. The scene uses whole numbers only. It plays to the end once started (`idle_playing` tells the keymap not to rest yet), then stops at rest or starts again. A minute takes roughly 0.45 MB of flash.
