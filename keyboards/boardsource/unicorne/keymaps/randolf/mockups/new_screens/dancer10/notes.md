# WANNABE · Solo

The short-haired dancer in the black shoulder-cutout top. Three excerpts from the supplied 1920×1080, 60 fps practice recording. The cuts are at player frames 0, 188 and 330 (source seconds 16.55, 34.75 and 60.45). 427 frames, 21.35 seconds, 115331 bytes of animation tables. No rig or synthetic motion. The floor stays fixed during jumps. Neighboring hands, flying hair and white shoes are the least certain parts of the mattes. Two blurred frames borrow a nearby lower-leg mask.

White clothes and hair surround black skin with a one-pixel edge. The local player and GIF run at 20 fps. Keys throw particles. The panel freezes at rest. Desktop mockup only, no hardware timing or firmware changes.

To rebuild from this folder with the original file path in VIDEO and a fresh work directory, use macOS Vision, FFmpeg, Pillow, OpenCV and NumPy.

```sh
work=$(mktemp -d)
py=python3
"$py" -IB extract.py "$VIDEO" "$work"
swiftc -O ../dancer8/cutout.swift -o "$work/cutout"
"$work/cutout" "$work"
"$py" -IB trace.py "$work"
python3 player.py
"$py" -I ../common/render.py . 21350 21350 1500
```
