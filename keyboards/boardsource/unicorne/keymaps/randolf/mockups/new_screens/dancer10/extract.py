"""Crop around the short-haired dancer in the black cold-shoulder top."""

from pathlib import Path
import subprocess, sys
from PIL import Image

# Source seconds and horizontal tracking marks in the 1920-wide recording.
shots = [
    (
        16.55,
        25.95,
        [(16.55, 951), (18, 951), (18.65, 953), (19, 960), (22, 960), (25.95, 960)],
    ),
    (27.05, 33.35, [(27.05, 818), (28.6, 807), (30, 792), (31.5, 788), (33.35, 783)]),
    (
        34.75,
        41.85,
        [
            (34.75, 650),
            (35.6, 648),
            (36.5, 625),
            (37.5, 643),
            (38.5, 650),
            (39.5, 644),
            (40.5, 630),
            (41.85, 612),
        ],
    ),
    (
        60.45,
        65.3,
        [
            (60.45, 1150),
            (61.5, 1175),
            (62.5, 1180),
            (63.5, 1180),
            (64.5, 1240),
            (65.3, 1250),
        ],
    ),
]


def frames():
    for shot, (start, end, marks) in enumerate(shots):
        for i in range(round((end - start) * 20)):
            t = start + i / 20
            for (a, x), (b, y) in zip(marks, marks[1:]):
                if t <= b:
                    yield shot, t, round(x + (y - x) * (t - a) / (b - a))
                    break


if __name__ == "__main__":
    dest = Path(sys.argv[2])
    dest.mkdir(exist_ok=True)
    for shot, (start, end, _) in enumerate(shots):
        if shot == 1:
            continue  # crossing in the crowded formation
        y = 240 if shot == 3 else 310
        h = 880 - y
        proc = subprocess.Popen(
            [
                "ffmpeg",
                "-v",
                "error",
                "-ss",
                str(start),
                "-i",
                sys.argv[1],
                "-map",
                "0:v:0",
                "-frames:v",
                str(round((end - start) * 20)),
                "-vf",
                f"select=not(mod(n\\,3)),crop=1920:{h}:0:{y}",
                "-fps_mode",
                "passthrough",
                "-pix_fmt",
                "rgb24",
                "-f",
                "rawvideo",
                "-",
            ],
            stdout=subprocess.PIPE,
        )
        for n, (s, t, x) in enumerate(frames()):
            if s != shot:
                continue
            data = proc.stdout.read(1920 * h * 3)
            half = [105, 110, 135, 135][shot]
            if 493 <= n <= 503:
                half = 190
            if 18.5 <= t <= 18.95:
                half = 84
            if 355 <= n <= 389:
                x += 15
            Image.frombytes("RGB", (1920, h), data).crop(
                (x - half, 0, x + half, 500 if s == 0 else h)
            ).save(dest / f"{n:04}.png", compress_level=1)
        assert proc.wait() == 0
