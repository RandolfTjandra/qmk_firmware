static void render(uint32_t t_ms) {
    int f      = t_ms / 50;
    int height = 46 + wave(f - 40, 30);
    int tip = 92 - height, left = 10 + wave(f, 2);
    for (int j = 0; j < 2; j++) {
        for (int i = 0; i < 80; i++) {
            int y     = 82 - i;
            int phase = (i + 160 - f + 17 * j) % 40;
            if (phase > 20 || (phase > 14 && phase < 18)) continue;
            int x = 4 + j * 23 + wave(f * 2 + y * 4 + j * 55, 2);
            dot(x, y, 1);
            if (phase < 6) dot(x + 1, y, 1);
        }
    }
    draw(bowl, 0, 84, 1);
    line(1, 117, 30, 117, 1);
    line(7, 119, 24, 119, 1);
    for (int j = 0; j < 2; j++) {
        int y = tip + j * 4;
        for (int i = -2; i <= 3; i++)
            line(left - 2, y + i + 1, 31, y - 8 + i, 0);
    }
    for (int j = 0; j < 2; j++) {
        int y = tip + j * 4;
        line(left - 2, y + 1, 31, y - 8, 1);
        line(left - 2, y + 2, 31, y - 7, 1);
    }
    for (int i = 0; i <= height + 4; i++) {
        int y = tip - 1 + i;
        int x = left + 1 + (12 - left) * i / height + wave(3 * f - i * 3, i < 6 ? 0 : i < 12 ? 1 : 2);
        for (int j = 0; j < 4; j++) {
            int u = x + 2 * j + (j == 3 && i > 10 ? wave(4 * f - i * 4, 1) + 1 : 0);
            dot(u, y, 1);
            if (!i && j < 3) dot(u + 1, y, 1);
            if (i) dot(u + 1, y, 0);
        }
    }
}
