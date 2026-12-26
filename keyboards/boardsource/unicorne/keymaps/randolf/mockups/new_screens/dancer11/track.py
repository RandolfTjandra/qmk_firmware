"""Direct a portrait window through the full group performance at 20 fps."""

import sys
from pathlib import Path
import cv2 as cv
import numpy as np
from recover import repairs
from limbs import restore

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "dancer10"))
from outline import skin_mask
from extract import frames as solo_frames

cv.setNumThreads(1)
work = Path(sys.argv[1])
stage = work / "stage"
N = 3760
reuse = "--reuse-masks" in sys.argv


def smooth(a, r):
    w = np.bartlett(2 * r + 3)[1:-1]
    return np.convolve(np.pad(a, r, mode="edge"), w / w.sum(), "valid")


def envelope(a, r, high=True):
    windows = np.lib.stride_tricks.sliding_window_view(
        np.pad(a, r, mode="edge"), 2 * r + 1
    )
    return (np.max if high else np.min)(windows, axis=1)


def mask(i):
    path = stage / f"{i:04}.mask.png"
    if not path.exists():
        return None
    m = cv.imread(str(path), 0)
    if m is None:
        return None
    for a, b, l, r in repairs:
        if a <= i < b:
            side = cv.imread(str(work / "sides" / f"{i:04}.mask.png"), 0)
            m[50:370, l:r] = np.maximum(m[50:370, l:r], side)
    # Reject isolated background fragments and reflections at the base of the wall.
    _, lab, stats, _ = cv.connectedComponentsWithStats((m > 96).astype("uint8"))
    keep = stats[:, 4] > 350
    keep[0] = False
    return m * keep[lab]


def bounds(m):
    x, y, w, h = cv.boundingRect((m > 100).astype("uint8"))
    return x, y, x + w, y + h


# Reuse the decoded masks on tracking and raster passes.
cache = np.memmap(
    work / "masks.cache",
    mode="c" if reuse else "w+",
    shape=(N, 400, 760),
    dtype="uint8",
)
# Restore missing outside dancers in the wide masks using the existing
# solo traces, positioned at their original coordinates before camera tracking.
solo = {}
for n, (shot, t, mid) in enumerate(solo_frames()):
    if shot == 1:
        continue
    i = round((t - 2.55) * 20)
    if 355 <= n <= 389:
        mid += 15
    solo[i] = (n, mid, 20 if shot == 3 else 55)
boxes = []
source = []
for i in range(N):
    m = cache[i] if reuse else mask(i)
    if m is None or m.sum() < 250000:
        print("missing mask", i)
        source.append(source[-1])
        boxes.append(boxes[-1])
    else:
        if not reuse:
            cache[i] = m
        if i in solo:
            n, mid, y = solo[i]
            extra = cv.imread(str(work / "clean" / f"{n:04}.png"), 0)
            extra = cv.resize(extra, None, fx=0.5, fy=0.5, interpolation=cv.INTER_AREA)
            left = round(mid / 2 - 100 - extra.shape[1] / 2)
            region = cache[i, y : y + extra.shape[0], left : left + extra.shape[1]]
            np.maximum(region, extra, out=region)
        boxes.append(bounds(cache[i]))
        source.append(i)
L, T, R, B = np.array(boxes).T


# Median ground and height preserve jumps, head tosses and crouches.
def median(a, r):
    return np.median(
        np.lib.stride_tricks.sliding_window_view(np.pad(a, r, mode="edge"), 2 * r + 1),
        axis=1,
    )


# Keep the floor still through jumps. Use one coordinate system for the entire
# shot, including moments when two people share the portrait.
floor = smooth(envelope(median(B, 5), 6), 10)
height = smooth(np.maximum(155, median(B - T, 24)), 14)
centre = smooth((L + R) / 2, 18)
spread = smooth(R - L, 20)
# Lead the camera toward a different part of the formation every few bars.
# During the three solo passages aim at the same positions as the solo edit.
marks = [
    (0, 0),
    (80, 0),
    (135, 0.12),
    (205, 0),
    (280, 0),
    (468, 0),
    (515, -0.27),
    (625, -0.31),
    (780, -0.32),
    (837, 0),
    (935, 0.29),
    (1000, 0.30),
    (1080, -0.17),
    (1145, 0.17),
    (1255, 0.21),
    (1330, 0),
    (1450, -0.32),
    (1560, 0.24),
    (1640, 0.29),
    (1740, 0),
    (1820, -0.30),
    (1920, 0.03),
    (1990, 0.32),
    (2080, 0.32),
    (2190, -0.22),
    (2290, -0.26),
    (2400, 0.25),
    (2460, 0.24),
    (2550, 0),
    (2620, -0.26),
    (2700, 0.13),
    (2810, 0.32),
    (2910, -0.03),
    (3010, -0.31),
    (3110, -0.28),
    (3200, 0.1),
    (3300, 0.32),
    (3430, 0),
    (3530, -0.27),
    (3640, 0.15),
    (3710, 0),
    (3759, 0),
]
aim = centre + spread * np.interp(np.arange(N), *zip(*marks))
aim[280:468] = 378
aim[644:786] = np.interp(np.arange(142), [0, 36, 80, 141], [225, 218, 224, 207])
aim[1158:1255] = np.linspace(475, 525, 97)
# Follow the centre line through the crossing and low floor sequence.
# The white top at stage right intermittently disappears against the wall.
for points in [
    [(1480, 386), (1500, 391), (1520, 376), (1540, 315), (1570, 350)],
    [
        (2640, 349),
        (2690, 380),
        (2740, 380),
        (2760, 338),
        (2780, 378),
        (2800, 418),
        (2820, 384),
        (2840, 350),
        (2860, 357),
        (2885, 389),
    ],
]:
    first, last = points[0][0], points[-1][0]
    aim[first:last] = np.interp(np.arange(first, last), *zip(*points))
aim = smooth(aim, 14)

# Find a continuous route through torso centres. A hard travel limit prevents
# teleporting between peaks. Penalise empty space but allow it during a pan.
xs = np.arange(0, 760, 4)
delta = abs(xs[:, None] - xs[None, :])
history = []
score = np.zeros(len(xs))
for i in range(N):
    m = cache[source[i]]
    h = height[i]
    top = max(0, int(floor[i] - 0.90 * h))
    base = int(floor[i] - 0.18 * h)
    p = m[top:base].mean(axis=0) / 255
    integral = np.cumsum(np.r_[0, p])

    def avg(x, width):
        a = np.clip((x - width).astype(int), 0, len(p))
        b = np.clip((x + width).astype(int), 0, len(p))
        return (integral[b] - integral[a]) / (2 * width)

    core = avg(xs, h * 0.069)
    sides = avg(xs + h * 0.18, h * 0.032) + avg(xs - h * 0.18, h * 0.032)
    quality = core * 2.15 - sides * 0.45 - abs(xs - aim[i]) / h * 2.75
    cost = (delta / (0.046 * h)) ** 2 + delta * 0.014
    cost[delta > h * 0.067] = np.inf
    scores = score[:, None] - cost
    history.append(scores.argmax(axis=0))
    score = quality + scores.max(axis=0)
path = [score.argmax()]
for prev in history[:0:-1]:
    path.append(prev[path[-1]])
# Scale follows the recorded stage, never the amount of empty space in
# the crop. Carry the camera through gaps, easing in and out at each end.
width = smooth(height, 32) * 0.35
# Give outstretched arms and travelling steps room at their full extension.
# The same eased lens limit applies on the way in and out.
for start, stop, span in [
    (903, 941, 104),
    (1019, 1044, 96),
    (1067, 1098, 111),
    (1100, 1121, 98),
    (1360, 1393, 119),
    (1585, 1616, 114),
    (2356, 2388, 116),
    (2586, 2612, 115),
    (2880, 2920, 111),
    (3246, 3276, 119),
    (3328, 3376, 115),
    (3597, 3655, 123),
]:
    width[start:stop] = np.maximum(width[start:stop], span)
lens = np.log(np.maximum(width, (floor - T) * 32 / 119))
for curve in [lens, lens[::-1]]:
    for i in range(1, N):
        curve[i] = max(curve[i], curve[i - 1] - 0.009)
width = np.exp(smooth(envelope(lens, 4), 10))
x = xs[path[::-1]].astype(float)
# Bound travel in OLED columns, including approaches to a moving target.
limit = width * 2.15 / 32
for trajectory, step in [(x, limit), (x[::-1], limit[::-1])]:
    for i in range(1, N):
        trajectory[i] = trajectory[i - 1] + np.clip(
            trajectory[i] - trajectory[i - 1], -step[i], step[i]
        )
x = smooth(x, 7)
speed = np.abs(np.gradient(x))
assert np.max(np.abs(np.diff(x)) * 32 / width[:-1]) < 2.3
np.save(work / "camera.npy", np.stack([x, floor, width]))
print(
    "Max pan in OLED pixels per frame",
    np.max(speed * 32 / width),
    "max zoom step",
    np.max(abs(np.diff(np.log(width)))),
)


def sample(m, x, y, width, rows):
    k = width / 128
    matrix = np.array([[k, 0, x - width / 2], [0, k, y - rows * 4 * k]])
    grid = cv.warpAffine(
        m, matrix, (128, rows * 4), flags=cv.INTER_LINEAR | cv.WARP_INVERSE_MAP
    )
    return cv.resize(grid, (32, rows), interpolation=cv.INTER_AREA)


def write_rows(frames):
    packed = np.packbits(frames, axis=-1, bitorder="little").view("<u4").reshape(N, -1)
    np.save(work / "frames.npy", frames)
    # A local dictionary per 940 frames keeps the row index 16-bit even
    # when the entire song contains more than 65536 distinct row patterns.
    vocab = []
    indices = []
    bases = []
    for first in range(0, N, 940):
        values, idx = np.unique(packed[first : first + 940], return_inverse=True)
        assert len(values) < 65536
        bases.append(len(vocab))
        vocab.extend(values)
        indices.extend(idx.ravel())
    indices = np.array(indices)
    print("rows", len(vocab), "flash", len(vocab) * 4 + packed.size * 2)

    with (work / "dance.h").open("w") as out:
        print(
            "// Generated by dancer11/track.py. One index per row, 20 frames per second.",
            file=out,
        )
        print(f"#define DANCE_FRAMES {N}", file=out)
        for name, bits, values in [
            ("base", 32, bases),
            ("pattern", 32, vocab),
            ("steps", 16, indices.ravel()),
        ]:
            print(f"static const uint{bits}_t dance_{name}[] = {{", file=out)
            for j in range(0, len(values), 24):
                print(",".join(map(hex, values[j : j + 24])) + ",", file=out)
            print("};", file=out)


frames = []
for i in range(N):
    color = cv.imread(str(stage / f"{source[i]:04}.jpg"))[100:500, 100:860]

    # Sample all visible silhouettes together so a dancer can enter from either edge.
    def portrait(image):
        return sample(image, x[i], floor[i] + width[i] / 32, width[i], 122)

    neighbors = (cache[source[max(i - 1, 0)]], cache[source[min(i + 1, N - 1)]])
    matte = restore(i, color, cache[source[i]], neighbors)
    body = portrait(matte) > 107
    skin = portrait(skin_mask(color)) > 91
    inside = cv.erode(
        body.astype("uint8"),
        np.ones((3, 3), np.uint8),
        borderType=cv.BORDER_CONSTANT,
        borderValue=0,
    )
    body &= ~(skin & (inside > 0))
    frames.append(body)
print("Body pixels", np.percentile(np.sum(frames, axis=(1, 2)), [0, 1, 50, 99, 100]))
write_rows(np.stack(frames))
