# One dancer
One body, one head of hair and one camera, dancing two routines. No moon: night sky, mist and dust.

- `motion.h` from `combine.py <work folder>`: joints read from three clips with macOS Vision (`pose.swift`), hand-placed where the detector lost her (`fixes.py`), put on fixed bone lengths and blended from move to move. The first GIF is mirrored so its low pose faces the same way as the heart clip's. 196 frames, 9.8 s, about 30 KB. The work folder needs each clip's frames as NNNN.png.
- `dance.h` from `choreo.py`: Claude's own choreography, written as keyframes on the beat. 269 frames, 13.4 s, about 41 KB. Moves inspired by all five clips; nothing traced.
- `scene.c` draws either (define MOTION to pick the file). Whole-number maths only.
- Lower legs in the heart clip and the first GIF are out of the picture, so they're invented.
- The two dance-practice clips aren't traced yet, only used as inspiration.
- Rests: freezes. Not in the firmware, not timed on the RP2040. Sharing the traced routine publicly would need the clip owners' permission.
