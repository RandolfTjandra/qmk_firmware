# Knitting: a scarf knitted one stitch per key

Two crossed needles at the top knit a scarf, one stitch per keypress. A ball of yarn in the corner turns and shrinks as it feeds the yarn. The stitches are a knit V texture, and the pattern is knitted in bold stitches: the first scarf spells ランドルフ from top to bottom, the next has hearts and stripes, and they take turns. When the scarf reaches the bottom it is cast off with a chain and a fringe. The needles lift away and the scarf slides off the screen. Then fresh needles come down, a new ball grows in, and the next scarf starts.

- **Typing:** every key adds one stitch, from right to left along the row. The right needle jabs and both needles shift along. A finished row lowers the fabric by one stitch height. Each scarf is 7 × 34 = 238 stitches. Keys pressed during the cast-off are saved (up to 8).
- **At rest:** the screen freezes on the scarf in progress. If rest arrives during the cast-off or slide, it jumps to the fresh needles.
- **Render:** `render.py ../knitting 50000 44000 2000`. This knits the ランドルフ scarf, casts it off, knits the hearts scarf, then starts a third.
- **Still to improve:** the V texture is fairly dense, so the lettering reads best on the real screen and not when zoomed in. The needles could carry visible loops of the cast-on. The new ball could roll in from the side instead of growing in place.
