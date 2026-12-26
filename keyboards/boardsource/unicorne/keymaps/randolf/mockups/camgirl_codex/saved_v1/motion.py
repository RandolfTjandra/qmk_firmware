"""Timing sheet. One unit is one exposure at 20 fps. All floats are build-time."""

from math import cos, pi, sin

COUNT = 260


def clamp(x):
    return min(1, max(0, x))


def ease(x):
    x = clamp(x)
    return x * x * (3 - 2 * x)


def keys(t, *poses):
    for (a, x), (b, y) in zip(poses, poses[1:]):
        if t <= b:
            return x + (y - x) * ease((t - a) / (b - a))
    return poses[-1][1]


# Mouth exposures. M closed, S smile, I spread, E mid, A open, U small, O round.
# The held sounds, lip closures and breath between lines matter more than the
# number of different drawings. The last beat opens into a laugh.
# fmt: off
lines = {
    0:'S', 90:'M', 96:'U', 99:'M', 103:'S',
    110:'M', 112:'I', 113:'E', 116:'I', 119:'S',
    125:'M', 126:'I', 128:'U', 129:'O', 132:'U', 133:'E', 136:'M',
    137:'I', 138:'E', 141:'I', 143:'U', 147:'M', 150:'S',
    171:'M', 173:'U', 174:'A', 177:'E', 178:'M', 182:'S',
    186:'I', 187:'E', 189:'U', 191:'M', 192:'I', 193:'A', 196:'E',
    197:'I', 199:'S', 202:'E', 203:'A', 207:'E', 209:'S',
    220:'M', 222:'U', 227:'S',
}
# fmt: on


def lips(t):
    return lines[max(f for f in lines if f <= max(t, 0))]


def eyes(t):
    for start in (42, 78, 104, 155):
        i = t - start
        if 0 <= i < 5:
            return ("lower", "shut", "shut", "half", "lower")[i]
    if 200 <= t <= 211:
        return "happy" if 201 <= t <= 210 else "half"
    return "open"


def camera(t):
    # The viewfinder tilts after her upward glance, then settles on the path.
    # Switch distance while the subject is entirely below the frame.
    pan = keys(t, (0, 0), (3, -1), (10, 0), (222, 0), (240, 122), (245, 122), (260, 0))
    x = 0.75 * sin(2 * pi * t / 65) + 0.45 * cos(2 * pi * t / 26)
    y = 0.85 * sin(2 * pi * t / 52) - 0.55 * sin(2 * pi * t / 20)
    return x, y + pan


def walk(f):
    # A smooth brake over the final half-stride.
    return 1 - ease((f - 93) / 12)


def phase(f):
    return (f - 1) * pi / 10


def size(f):
    # Linear travel in depth, followed by two separate leans into the lens.
    k = min(1, max(0, (f - 93) / 12))
    distance = min(f, 93) + 12 * (k - k**3 + k**4 / 2)
    return 1 / (3.16 - 2.08 * distance / 99) + keys(
        f,
        (101, 0),
        (117, 0.095),
        (122, 0.08),
        (148, 0.16),
        (163, 0.16),
        (175, 0.09),
        (183, 0.11),
        (199, 0.23),
        (210, 0.20),
        (223, 0.11),
    )


def sway(f):
    return walk(f) * 2.65 * sin(phase(f))


def bob(f):
    return walk(f) * (1.6 * cos(2 * phase(f)) + 0.32 * sin(4 * phase(f)))


def inclination(f):
    return walk(f) * 0.042 * sin(phase(f - 2)) + keys(
        f,
        (96, 0),
        (103, 0.045),
        (111, -0.025),
        (120, -0.085),
        (129, -0.06),
        (148, -0.195),
        (158, -0.17),
        (174, 0.095),
        (181, 0.065),
        (197, 0.135),
        (205, 0.065),
        (214, 0.105),
        (224, -0.085),
    )


def breeze(f):
    return 1.8 * sin(f * 0.095) + 1.5 * sin(0.169 * f + 0.6) + 0.7 * sin(f * 0.28)


def lean(f):
    return 0.65 * sin(0.13 * f) + keys(
        f, (97, 0), (118, -1), (126, -0.55), (149, -1.35), (176, 0.65), (199, 1.25), (224, -0.4)
    )


def nod(f):
    return 0.65 * sin(f * 0.18) + keys(
        f,
        (95, 0),
        (102, 2.3),
        (108, -0.7),
        (114, 0.9),
        (120, 0),
        (133, 1.3),
        (147, -1.4),
        (159, -0.7),
        (173, -2),
        (178, 2.1),
        (184, -0.55),
        (197, 0.6),
        (201, 2.6),
        (206, -0.9),
        (210, 0.8),
        (216, 0),
        (224, -3.7),
    )
