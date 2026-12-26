"""Timing sheet for the 20 fps loop. The angles and curves are build-time only."""

from math import cos, pi, sin

COUNT = 260
CONTACT = 216
PUSH = 221
CUT = 241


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
# fmt: off
lines = {
    0:'S', 35:'M', 41:'U', 44:'M', 48:'S',
    # Greeting, two waves of her hand
    52:'I', 53:'A', 57:'E', 59:'I', 62:'S', 67:'U', 68:'O',
    71:'U', 73:'M', 75:'S',
    # Lean in, ask a question, wait
    86:'M', 88:'I', 89:'E', 92:'I', 95:'S',
    101:'M', 102:'I', 104:'U', 105:'O', 108:'U', 109:'E', 112:'M',
    113:'I', 114:'E', 117:'I', 119:'U', 123:'M', 126:'S',
    # Reply and laugh
    144:'M', 146:'U', 147:'A', 150:'E', 151:'M', 155:'S',
    159:'I', 160:'E', 162:'U', 164:'M', 165:'I', 166:'A', 169:'E',
    170:'I', 172:'S', 175:'E', 176:'A', 180:'E', 182:'S',
    # A last word and a wink
    189:'M', 191:'I', 193:'E', 196:'U', 198:'S',
    205:'I', 207:'E', 210:'S', 221:'A',
}
# fmt: on


def lips(t):
    return lines[max(f for f in lines if f <= max(t, 0))]


def eyes(t, side):
    for start in (21, 44, 80, 131, 186):
        i = t - start
        if 0 <= i < 5:
            return ("lower", "shut", "shut", "half", "lower")[i]
    if 173 <= t <= 184:
        return "happy" if 174 <= t <= 183 else "half"
    if 217 <= t <= 227:
        return "half" if t == 217 else "happy"
    if side == 1 and 198 <= t <= 211:
        return "happy" if 199 <= t <= 210 else "half"
    return "open"


def camera(t):
    # A small nod in reply. Her palm makes contact and takes up the slack
    # before pushing. The camera continues past the hand and springs back.
    pan = keys(
        t,
        (0, 0),
        (3, -1),
        (10, 0),
        (128, 0),
        (134, -4.5),
        (140, 1.7),
        (146, 0),
        (CONTACT, 0),
        (CONTACT + 2, -3),
        (PUSH - 1, 0),
        (PUSH + 11, 132),
        (237, 117),
        (241, 123),
        (244, 121),
        (COUNT, 0),
    )
    jolt = keys(t, (CONTACT, 0), (218, 2), (PUSH, -1), (226, -4), (231, 3), (236, -1), (241, 0))
    x = 0.75 * sin(2 * pi * t / 65) + 0.45 * cos(2 * pi * t / 26)
    y = 0.85 * sin(2 * pi * t / 52) - 0.55 * sin(2 * pi * t / 20)
    return x + jolt, y + pan


def walk(f):
    return 1 - ease((f - 40) / 12)


def phase(f):
    return (f - 1) * pi / 10


def size(f):
    # About half the frame width at the start. Brake on the last step.
    k = clamp((f - 40) / 12)
    distance = min(f, 40) + 12 * (k - k**3 + k**4 / 2)
    return 1 / (1.97 - 0.89 * distance / 46) + keys(
        f,
        (48, 0),
        (59, 0.035),
        (72, 0.008),
        (93, 0.095),
        (98, 0.08),
        (124, 0.16),
        (139, 0.16),
        (148, 0.09),
        (156, 0.11),
        (172, 0.23),
        (183, 0.20),
        (192, 0.075),
        (197, 0.05),
        (215, 0.15),
        (224, 0.10),
    )


def sway(f):
    return walk(f) * 2.65 * sin(phase(f))


def bob(f):
    return walk(f) * (1.6 * cos(2 * phase(f)) + 0.32 * sin(4 * phase(f)))


def inclination(f):
    return walk(f) * 0.042 * sin(phase(f - 2)) + keys(
        f,
        (40, 0),
        (47, 0.045),
        (57, -0.14),
        (69, -0.09),
        (82, 0.04),
        (96, -0.085),
        (105, -0.06),
        (124, -0.195),
        (134, -0.17),
        (147, 0.095),
        (154, 0.065),
        (170, 0.135),
        (178, 0.065),
        (187, 0.105),
        (195, -0.025),
        (202, -0.17),
        (211, -0.135),
        (222, 0.055),
    )


def breeze(f):
    return 1.8 * sin(f * 0.095) + 1.5 * sin(0.169 * f + 0.6) + 0.7 * sin(f * 0.28)


def lean(f):
    return 0.55 * sin(0.13 * f) + keys(
        f,
        (44, 0),
        (58, -2.8),
        (69, -2.35),
        (83, 0),
        (94, -1),
        (102, -0.55),
        (125, -1.35),
        (149, 0.65),
        (172, 1.25),
        (193, 0),
        (203, -2.4),
        (222, -0.5),
    )


def nod(f):
    return 0.65 * sin(f * 0.18) + keys(
        f,
        (39, 0),
        (47, 2.3),
        (54, -1.5),
        (61, 0.55),
        (68, -0.4),
        (80, 1.5),
        (85, -0.7),
        (90, 0.9),
        (96, 0),
        (109, 1.3),
        (123, -1.4),
        (132, -0.7),
        (146, -2),
        (151, 2.1),
        (157, -0.55),
        (170, 0.6),
        (174, 2.6),
        (179, -0.9),
        (183, 0.8),
        (189, 0),
        (195, -1.4),
        (201, 1.1),
        (207, -1.2),
        (214, 1.1),
        (221, -1),
    )
