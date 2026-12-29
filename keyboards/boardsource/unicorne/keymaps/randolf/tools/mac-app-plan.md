# Plan: the screen picker as a Mac app

Status: planned 2026-12-30, not started.

**Goal:** `~/Applications/Screen Picker.app`: the picker in a window of its own, with a Dock icon, and no starting it by hand.
It keeps working in a browser at http://localhost:8765. It only works on a Mac that has this repo, Homebrew's QMK and `tools/.venv`.

## How

Same approach as fan-cam's app: a small Swift window (WKWebView) around the local server. Start from fan-cam's `src/window.swift`
and `src/dock.py`. No new dependencies.

1. `tools/window.swift`: the window. Keep from fan-cam: starting the server when it doesn't answer, reloading after a lost
   connection, outside links (fan-cam's site) opening in the browser, the menus, closing hides the window. Leave out: file
   picking, downloads, video.
2. `tools/make_app.py`: compiles it (`swiftc`), writes `Info.plist` (start command, address), makes the icon, signs it ad hoc
   and puts it in `~/Applications`. No personal paths in the files: work them out when it runs.
3. `tools/screens.py`: the changes below.
4. A short part in the readme.

## What has to be right

| | Why | What to do |
|---|---|---|
| Finding `qmk` and the ARM compiler | An app opened from the Dock doesn't look in `/opt/homebrew/bin`, so every build would fail (checked) | Put the folder `qmk` is in on `PATH` in the start command, filled in by `make_app.py` |
| Old server after an edit | Quitting the app leaves the server running, so a changed `screens.py` wouldn't show | The server says which version of the file it runs. If that's old, the app restarts it, but never while it's building or drawing previews |
| A build outliving the app | Quitting mustn't stop a build halfway | Start the server detached, as fan-cam does |
| Switches flipped but not built | They're in `sessionStorage`, which goes when the app quits | Use `localStorage`, and drop the draft when `idle_rotation.h` has changed since |
| Safari's engine instead of Chrome's | Only tried in Chrome so far | Check typing in the live preview (also that keys don't beep), the many GIFs, the messages in the corner, the header at narrow widths |

## Done when

- Opened from the Dock with no server running: the page comes up.
- A Unicorne build from the app works, and its files are in `outputs/unicorne/`.
- Quit during a build: it still finishes.
- Edit `screens.py`, reopen the app: the change is there.
- Open outputs, typing in a live preview, and the links to fan-cam work.

## To decide

- The icon.
- Whether quitting should also stop the server when it isn't doing anything (fan-cam leaves it running).
