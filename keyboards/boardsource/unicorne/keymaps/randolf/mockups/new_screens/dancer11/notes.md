# WANNABE · Full performance

Open both.html for Solo and Group together, or player.html for Group alone. The full cut uses 3,760 samples from the supplied 60 fps studio video, starting at 2.55 seconds and ending before 190.55 seconds. It omits title cards. Playback takes 188 seconds at 20 fps. The solo edit follows one dancer for three passages. Match source time pauses the full edit on the same frame.

One continuous portrait view follows the dancers. The camera moves across the formation and widens gradually for extended arms, kicks and travelling steps. The same stage mask stays in view throughout, including when another dancer enters from the edge. Overlapping members can merge, and fast movement or an occlusion can briefly lose detail. The portrait uses style C, with a one-pixel edge around exposed skin. The color thresholds are tuned to this recording, so shadows and reflections can change the fill. The comparison PNG was a hand-marked design study.

The group pass uses limbs.py to recover missed skin and clothing from the same source image. Large or detached additions require support in both adjacent masks. Frames 1078–1097 also use hand-traced elbow, wrist and fingertip positions to distinguish the raised arm from a hand behind it. The half-speed arm-comparison.gif covers 53.20–56.40 seconds without the decorative stars and floor.

Screen 55 follows VI in the enabled rotation. Four dictionaries hold reusable 32-bit rows. Each frame looks up 122 rows with 16-bit indices. The indices reset every 940 frames. The desktop test in player.py checks the full loop, rest and the orientation of every firmware frame. Hardware timing is untested.

## Rebuild

Run from this folder on macOS with Swift, FFmpeg, Pillow, NumPy and OpenCV. Set VIDEO to the original file. Intermediate images stay outside the repository.

```sh
work=$(mktemp -d)
mkdir "$work/stage"
ffmpeg -loglevel error -ss 2.55 -i "$VIDEO" -map 0:v:0 -vf 'select=not(mod(n\,3)),scale=960:540' -fps_mode passthrough -frames:v 3760 -start_number 0 -q:v 2 "$work/stage/%04d.jpg"
swiftc -O group.swift -o "$work/groupmask"
"$work/groupmask" "$work/stage"
swiftc -O ../dancer8/cutout.swift -o "$work/cutout"
python3 ../dancer10/extract.py "$VIDEO" "$work/final"
"$work/cutout" "$work/final"
python3 ../dancer10/trace.py "$work/final" "$work/clean"
python3 ../dancer10/player.py
python3 recover.py "$work"
"$work/cutout" "$work/sides"
python3 track.py "$work"
cp "$work/dance.h" ../../../screens/wannabe/dance.h
python3 player.py
```
