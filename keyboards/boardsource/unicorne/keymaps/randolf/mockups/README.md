# Right-screen mockups and compare pages

Python previews of ideas for the right OLED, seated view (32 wide x 128 tall).
Open `all_screens/all_screens.html` for every screen in the firmware, or `gta/compare.html` for the GTA mockups.

## Status (2026-11-29)

- **GTA-vibe screens** (`gta/`): six stars, mission passed / wasted, sunset drive,
  neon skyline. **Built** into `idle_screens.c` (2026-11-29); sunset drive is built but
  disabled in `idle_screen_on` (oled_user.c).
- **All screens** (`all_screens/all_screens.html`): every idle screen rendered from the
  firmware code, marked in rotation / disabled.
- **ランドルフ styled per screen** (`gta/fonts_final.png`): a different kana style for
  each idle screen (LED dots for the train, blocky code for the rain, brush for the
  hanko, Klee handwriting for the cassette, rounded for Chiikawa's day, mincho for
  sakura, bubbly for the lava lamp, thin line for the oscilloscope, heavy for
  pachinko; Chiikawa / echo / typing keep the logo kana). Not yet approved.

## Re-rendering

Needs Pillow (`python3 -m venv /tmp/venv && /tmp/venv/bin/pip install pillow`), then
from `gta/`: `/tmp/venv/bin/python gta.py` (the four screens) or `sheet.py` (font sheet).
`pix7.pkl` holds the hand-drawn 7x7 kana used for the LED-dot and blocky styles.
`kai_anim.py` (one folder up) has the shared drawing helpers and the logo loader.
