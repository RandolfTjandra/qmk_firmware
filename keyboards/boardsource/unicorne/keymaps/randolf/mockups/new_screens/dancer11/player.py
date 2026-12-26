"""Compile the actual idle screen and verify a complete loop and OLED sleep."""

import base64
from pathlib import Path
import subprocess
import tempfile

here = Path(__file__).resolve().parent
km = here.parents[2]
with tempfile.TemporaryDirectory() as temp:
    exe = Path(temp) / "player"
    subprocess.run(
        [
            "cc",
            "-std=c11",
            "-O2",
            "-Wall",
            "-Wno-unused-function",
            "-fsanitize=address,undefined",
            "-I",
            str(here.parent / "common"),
            f'-DSCENE="{here/"scene.c"}"',
            str(here.parent / "common/main.c"),
            "-o",
            str(exe),
        ],
        check=True,
    )
    result = subprocess.run(
        [str(exe), "192000", "188500", "1000"], capture_output=True, check=True
    )
    data = result.stdout
    assert len(result.stderr) == 3840 and len(data) == 3840 * 512
    assert data[: 512 * 10] == data[3760 * 512 : 3770 * 512]
    at_rest = [data[i * 512 : i * 512 + 512] for i, r in enumerate(result.stderr) if r]
    assert len(at_rest) > 20 and len(set(at_rest)) == 1
    print("Rest frames held:", len(at_rest))
    raw = data[: 3760 * 512]
    assert all(any(raw[i : i + 122 * 4]) for i in range(0, len(raw), 512))
    html = (
        (here / "player.template")
        .read_text()
        .replace("/*FRAMES0*/", base64.b64encode(raw).decode())
    )
    (here / "player.html").write_text(html)
    # The QMK screen has its own wrapper and orientation. Compare every byte
    # of the firmware harness output with the player after panel rotation.
    import numpy as np

    subprocess.run(
        [
            "cc",
            "-std=c11",
            "-O2",
            "-w",
            "-I",
            str(km),
            str(km / "tools/preview/harness.c"),
            str(km / "idle_screens.c"),
            *map(str, sorted(km.glob("screens/*.c"))),
            "-o",
            str(exe),
        ],
        check=True,
    )
    import re

    ids = re.findall(
        r"^\s+(IDLE_[A-Z]+),\s*//", (km / "idle_screens.h").read_text(), re.M
    )
    actual = subprocess.check_output(
        [str(exe), str(ids.index("IDLE_WANNABE")), "188000", "188000"]
    )
    bits = np.unpackbits(
        np.frombuffer(raw, np.uint8).reshape(-1, 128, 4), axis=2, bitorder="little"
    )
    rotated = np.packbits(
        bits[:, :, ::-1].transpose(0, 2, 1), axis=1, bitorder="little"
    )
    assert rotated.tobytes() == actual
    print("All 3760 frames match the idle-screen harness")

# Stream indexed GIF frames rather than keeping thousands of enlarged images.
from PIL import Image, GifImagePlugin

palette = [14, 16, 22, 215, 235, 255, 40, 42, 48, 0, 0, 0]
pixels = np.full((528, 144), 2, dtype="uint8")
display = pixels[8:-8, 8:-8]
with (here / "dancer11.gif").open("wb") as gif:
    for i, frame in enumerate(bits):
        display[:] = frame.repeat(4, axis=0).repeat(4, axis=1)
        display[3::4, :] = 0
        display[:, 3::4] = 0
        im = Image.fromarray(pixels)
        im.putpalette(palette)
        if not i:
            for block in GifImagePlugin.getheader(im, info={"loop": 0})[0]:
                gif.write(block)
        for block in GifImagePlugin.getdata(im, duration=50):
            gif.write(block)
    gif.write(b";")
with Image.open(here / "dancer11.gif") as check:
    assert check.n_frames == 3760
    check.seek(3759)
    assert check.info["duration"] == 50

# The comparison is self-contained so file:// access needs no local server.
both = (here / "both.template").read_text()
for label, folder in [("SOLO", here.parent / "dancer10"), ("GROUP", here)]:
    encoded = re.search(
        r'atob\("([A-Za-z0-9+/=]+)"\)', (folder / "player.html").read_text()
    ).group(1)
    both = both.replace(label + "_DATA", encoded)
(here / "both.html").write_text(both)
