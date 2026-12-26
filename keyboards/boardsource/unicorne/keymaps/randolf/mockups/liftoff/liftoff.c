static void render(int left, int right) {
    static int alt, boost, scroll, f;
    f = (f + 1) % 160;
    boost += 9 * (left + right);
    if (boost > 26) boost = 26;
    alt += boost ? boost - 4 : -16;
    if (alt < 0) alt = 0;
    if (alt > 560) alt = 560;
    scroll = (scroll + boost * 2) % 4096;
    for (int i = 0; i < 28; i++) {
        int x = (i * 17 + i * i * 3) % 32, y = (i * 43 + scroll / 16) % 128;
        line(x, y, x, y + boost / 10, 1);
    }
    draw(planet, 0, scroll / 16 - 3, 1);
    int y = 86 - alt / 8 + wave(f * 3, alt / 180);
    for (int j = 0; j < 28; j++)
        cv[y + j] &= ~(0x7fffffu << 4);
    draw(ship, 5, y, 1);
    if (boost) {
        int l = boost + wave(15 * f, 3) + 4;
        for (int i = 0; i < l; i++) {
            if (y + 29 + i < 128) cv[y + 29 + i] &= ~(0x7ffu << 10);
            int x = 15 + wave(i * 11 - f * 8, 1);
            int w = 4 * (l - i) / l;
            line(x - w, y + 29 + i, x + w, y + 29 + i, 1);
            if (i < l / 2) dot(x, y + 29 + i, 0);
        }
        boost--;
    }
    if (alt < 104) {
        line(1, 115 + alt / 8, 29, 115 + alt / 8, 1);
        for (int i = 0; i < 32; i++)
            line(i, 120 + alt / 8 + wave(i * 7, 2), i, 127 + alt / 8, 1);
    }
}
