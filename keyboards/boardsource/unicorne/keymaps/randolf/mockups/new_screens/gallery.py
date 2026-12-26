"""Build gallery.html: every new idea (new_screens/<idea>/) plus the unbuilt screensavers, one page.
Prints a JSON map of published path -> source file for the Artifact publish."""
import json, re
from pathlib import Path

NS = Path(__file__).resolve().parent
SS = NS.parent / 'screensavers'
SAVERS = [('helix', 'Double helix', 'Two strands spiral the full height and turn slowly; rungs dash when they pass behind.'),
          ('poly', 'Nested polyhedra', 'A wireframe icosahedron with a cube spinning the other way inside it; back edges dashed.'),
          ('torus', 'Wireframe torus', 'A donut tumbling; the back half dashed, so the hole opens and closes as it turns.'),
          ('galaxy', 'Spiral galaxy', 'A two-armed galaxy of 420 stars turning, rocking between face-on and edge-on.')]
# only screens I've checked go on the page: folder -> (title, caption)
APPROVED = {
    'shooter': ('Space shooter', 'Your idea. Every key fires a shot; the ship glides under its target, bugs swoop down in loops, and a cleared wave flies back in. Stop typing and the formation settles.'),
    'shishiodoshi': ('Shishi-odoshi', 'A bamboo deer-scarer. Every key drips water into the tube; when it fills it tips, pours into the basin, and clacks back against the rock (カン).'),
    'candle': ('Candle', 'A flame that flickers on its own and leans when you type, like breath. It slowly burns down, wax running down the sides; smoke curls up after a burst of typing.'),
    'cat': ('Sleepy cat', 'A cat curled up above ランドルフ, breathing slowly. Keys flick an ear; keep typing and it wakes up to watch, then yawns and goes back to sleep when you stop.'),
    'aquarium': ('Aquarium', 'Four fish, swaying weed and a bubbler. Every key drops a flake of food and the nearest fish race up to eat it.'),
    'ramen': ('Ramen', 'A bowl with nori, egg, naruto and pork. Steam curls up; while you type the chopsticks lift noodles and the steam picks up.'),
    'skyscraper': ('Skyscraper', 'Every key is a window bay; a crane builds the tower floor by floor. At the top the view pulls back to a night skyline, then the tower is demolished in a cloud of dust and rebuilt.'),
    'knitting': ('Knitting', 'One stitch per key. The scarf grows down the screen with ランドルフ knitted in, then the next one gets hearts and stripes. Finished scarves are cast off and slide away.'),
    'antfarm': ('Ant farm', 'Ants dig a little further with every key and haul the sand up to a hill. Over a session their tunnels spell ランドルフ.'),
    'boot': ('Computer start-up', 'An old-PC boot screen: memory count, device checks, a loading bar. Each key speeds it along, then the picture switches off like a CRT and powers back on as the logo.'),
    'ecg': ('Heart monitor', 'Your typing speed is the heart rate. Stop and it slows to a flatline; the next key shocks it back to life.'),
    'bounce': ('Bouncing name tag', 'ランドルフ bounces around like the old DVD logo. Every so often it hits a corner exactly, and the screen celebrates.'),
    'pendulum': ('Pendulum wave', 'Fourteen pendulums of different lengths drift into waves and snakes, then line up again. Typing speeds them up.'),
}
def esc(s):
    return s.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def notes(d):
    p = d / 'notes.md'
    if not p.exists():
        return d.name, ''
    lines = [l.strip() for l in p.read_text().splitlines() if l.strip()]
    title = re.sub(r'^#+\s*', '', lines[0]) if lines else d.name
    body = next((l for l in lines[1:] if not l.startswith('#') and not l.startswith('-') and not l.lower().startswith(('render', 'args'))), '')
    return title, body


files, new_cards = {}, []
for n, (title, body) in APPROVED.items():
    d = NS / n
    files[f'gifs/{d.name}.gif'] = str(d / f'{d.name}.gif')
    new_cards.append((d.name, title, body))
saver_cards = []
for n, t, b in SAVERS:
    files[f'gifs/ss_{n}.gif'] = str(SS / f'{n}.gif')
    saver_cards.append((f'ss_{n}', t, b))


def card(src, title, body, tag=''):
    return (f'<figure><div class="bezel"><img src="gifs/{src}.gif" alt="{esc(title)} preview" loading="lazy"></div>'
            f'<figcaption><b>{esc(title)}</b>{f"<span class=tag>{tag}</span>" if tag else ""}<span>{esc(body)}</span></figcaption></figure>')


html = f'''<title>Right Screen Ideas</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Space+Grotesk:wght@500;700&family=JetBrains+Mono:wght@400&display=swap">
<style>
/* layout: a wall of OLED strips at true aspect, captions under each; single dark look (it's an OLED) */
:root {{ --bg:#0d0f13; --panel:#16191f; --fg:#dfe6ef; --dim:#8b95a3; --ice:#d7ebff; --line:#262b33;
  --display:"Space Grotesk",system-ui,sans-serif; --mono:"JetBrains Mono",ui-monospace,monospace; color-scheme:dark }}
body {{ background:var(--bg); color:var(--fg); font:15px/1.5 system-ui,-apple-system,sans-serif;
  padding-block:24px 48px; padding-left:max(16px,env(safe-area-inset-left,0px)); padding-right:max(16px,env(safe-area-inset-right,0px)) }}
h1 {{ font:700 28px/1.1 var(--display); margin:0 0 6px; text-wrap:balance }}
h2 {{ font:500 13px var(--mono); letter-spacing:.12em; text-transform:uppercase; color:var(--dim); margin:36px 0 14px }}
p.lede {{ color:var(--dim); max-width:60ch; margin:0 }}
.grid {{ display:grid; grid-template-columns:repeat(auto-fill,minmax(150px,1fr)); gap:22px 16px }}
figure {{ margin:0; min-width:0 }}
.bezel {{ background:var(--panel); border:1px solid var(--line); border-radius:10px; padding:6px }}
img {{ display:block; width:100%; height:auto; image-rendering:pixelated; border-radius:4px }}
figcaption {{ margin-top:8px; display:grid; gap:3px; font-size:13px; color:var(--dim) }}
figcaption b {{ font:700 15px var(--display); color:var(--ice) }}
.tag {{ font:400 11px var(--mono); color:var(--dim); letter-spacing:.06em }}
@media (prefers-reduced-motion: reduce) {{ img {{ filter:none }} }}
</style>
<h1>Right screen ideas</h1>
<p class="lede">Seated view, 32 x 128, rendered from integer-only C that could drop into the firmware. Typing runs for the first part of each loop, then stops and the screen settles and holds still.</p>
<h2>New ({len(new_cards)})</h2>
<div class="grid">{''.join(card(*c) for c in new_cards) or '<p class="lede">Still being drawn.</p>'}</div>
<h2>Unbuilt 3D screensavers (from before)</h2>
<div class="grid">{''.join(card(*c) for c in saver_cards)}</div>
'''
(NS / 'gallery.html').write_text(html)
print(json.dumps(files))
