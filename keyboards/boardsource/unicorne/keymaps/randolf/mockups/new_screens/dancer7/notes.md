# Moon dancer, rotoscoped take
A real performance: motion capture of a professional waacking dancer, drawn as a realistic silhouette under a crescent moon. Crossing steps, kicks, wide stances, arms overhead and hands on hips, on an 11.3 s loop. The camera follows her.

- Motion data: AIST++ (Google LLC), CC BY 4.0, sequence gWA_sFM_cAll_d26_mWA0_ch08, 36.4-47.7 s. The licence needs this credit wherever the screen is shared. https://google.github.io/aistplusplus_dataset/
- `bake.py <motions.zip>` makes motion.h (226 frames, 26 joints, 3 x int16 = about 35 KB of flash). `mocap.py` reads the data and holds her proportions.
- `check.py <motions.zip> <name part>` finds impossible anatomy, where the capture lost the dancer. The first take (26.5-43.1 s) had her upper body flip back to front in the forward bend; bake.py now refuses a stretch like that.
- `player.py` builds player.html, the frame-by-frame page. dancer7.html is the older page and shows the first take.
- Typing: up to a quarter faster than the recording; keys throw dust from her hands.
- Resting: freezes on the current frame so the OLED can time out.
- Render args: 16000 14000 1500. Not in the firmware yet, not timed on the RP2040.
