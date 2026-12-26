"""Before `dance.py new`: the lights in this video go up and down and it's cut together from 136 shots, so this evens the
backdrop to one light grey and crops every shot to the dancers (prep.json). Makes video/evened.mp4, from the first beat on.
The committed dance was made from a copy that lagged one video frame between frames 916 and 1832, so 23 of the source_cuts in
project.json are one later than here. Starting over, use the cuts from prep.json.

    .venv/bin/python ../../dances/abracadabra/prep.py ../../dances/abracadabra/video/original/VIDEO.mkv OUT.mp4
"""
import json, subprocess, sys
from pathlib import Path
import cv2 as cv, numpy as np
START, FPS, W, H, OW, OH = 8.8, 20, 1920, 1080, 1424, 800  # seconds into the video; the picture worked on; the picture made
c = json.loads((Path(__file__).parent / 'prep.json').read_text()); cuts, windows = c['cuts'], c['windows']; N = cuts[-1]; F = c['video_fps']
src, out = sys.argv[1:3]; need = [round((START + k / FPS) * F) for k in range(N)]
p = subprocess.Popen(['ffmpeg', '-v', 'error', '-hwaccel', 'auto', '-ss', f'{(need[0] - .5) / F:.5f}', '-i', src, '-vf', f'scale={W}:{H}:flags=area', '-frames:v', str(need[-1] - need[0] + 1), '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-'], stdout=subprocess.PIPE)
q = subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-s', f'{OW}x{OH}', '-r', str(FPS), '-i', '-', '-ss', str(START), '-i', src, '-map', '0:v', '-map', '1:a:0', '-t', str(N / FPS),
                      '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '12', '-g', '10', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '192k', out], stdin=subprocess.PIPE)
j, im, shot = need[0] - 1, None, 0
for k, n in enumerate(need):
    while j < n:
        r = p.stdout.read(W * H * 3)
        if len(r) < W * H * 3: break
        im = np.frombuffer(r, 'u1').reshape(H, W, 3); j += 1
    s = cv.resize(im, (192, 108), interpolation=cv.INTER_AREA).reshape(-1, 3).astype(float); y = s.mean(axis=1)
    wall = np.maximum(s[(y >= np.percentile(y, 70)) & (y <= np.percentile(y, 92))].mean(axis=0), 5)  # the bright part of the picture is backdrop
    lut = np.stack([np.clip(np.arange(256) * (190 / v), 0, 255) for v in wall], axis=1).astype('u1').reshape(256, 1, 3)
    while k >= cuts[shot + 1]: shot += 1
    x, y, w, h = windows[shot]
    q.stdin.write(cv.resize(cv.LUT(im, lut)[y:y + h, x:x + w], (OW, OH), interpolation=cv.INTER_AREA if w > OW else cv.INTER_CUBIC).tobytes())
q.stdin.close(); sys.exit(q.wait())
