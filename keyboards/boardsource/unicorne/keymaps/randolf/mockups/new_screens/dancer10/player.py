"""Builds player.html: frame-by-frame page of the traced dance."""

import base64, subprocess, tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
common = here.parent / "common"
html = (here / "player.template").read_text()
for k, (d, a) in enumerate((("dancer10", ("21350", "21350", "1500")),)):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run(
            [
                "cc",
                "-std=c11",
                "-O2",
                "-w",
                "-I",
                str(common),
                f'-DSCENE="{here.parent/d/"scene.c"}"',
                str(common / "main.c"),
                "-o",
                t + "/run",
            ],
            check=True,
        )
        html = html.replace(
            f"/*FRAMES{k}*/",
            base64.b64encode(
                subprocess.run([t + "/run", *a], capture_output=True, check=True).stdout
            ).decode(),
        )
(here / "player.html").write_text(html)
print(len(html) // 1024, "KB")
