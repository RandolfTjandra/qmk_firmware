# ramen: a steaming bowl of ramen

A side view of a ramen bowl with a key-pattern band around it, holding nori, a pork slice, a soft-boiled egg half and a naruto slice. Soft curls of steam rise and fade out as they go up. Every few seconds the chopsticks lift a bundle of curly noodles, which stretch, sway and drip, and then lower them back into the bowl.

- Typing: the steam rises faster, curls wider and gets a third wisp. Lifts come more often and move quicker (about 4.2 s calm, about 2.2 s at speed), and the noodles drip more. Lifts only start while you are typing. About 0.7 s after you stop, the sticks ease back into the bowl on a spring, so the rest pose always has them down.
- Rest: chopsticks resting in the bowl, a faint wisp of steam, and nothing moves (0 frames change at rest).
- Render: `render.py ../ramen 20000 15000 2000`
- Art: `art.py` (plain Python) writes `art.h`, which holds a 70-row bowl bitmap and an opacity mask (about 560 bytes). It also writes `art.txt` to look over by eye. The steam, noodles, chopsticks and drips are drawn in code with whole-number maths only.
- Still to improve: at high typing speed the steam crosses the lifted noodles and the chopsticks, which gets a bit busy. The pork slice is the weakest topping (it reads as "a dark slab"). The drips are hard to see.
