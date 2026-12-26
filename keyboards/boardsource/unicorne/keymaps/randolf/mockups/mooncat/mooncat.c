static void render(uint32_t t_ms) {
    int f = t_ms / 50;
    draw(moon, 4, 15, 1);
    for (int i = 0; i < 21; i++) {
        int x = (i * 19 + 7) % 32, y = (i * 31 + 2) % 69;
        if (y > 11 && y < 42) continue;
        dot(x, y, 1);
        if (wave(2 * f + 31 * i, 20) > 18 && i % 2) {
            line(x - 1, y, x + 1, y, 1);
            line(x, y - 1, x, y + 1, 1);
        }
    }
    for (int i = 0; i < 2; i++) {
        int x = (f * 2 / 5 + 32 * i + 8) % 64 - 30, y = 31 + 20 * i;
        for (int j = -1; j <= 1; j++)
            draw(cloud, x + j, y - 1, 0);
        draw(cloud, x, y, 1);
    }
    for (int i = 0; i < 13; i++) {
        int x = 40 - (f - 67) * 2 + i;
        if (i < 7 || i % 2) dot(x, 60 - x / 2, 1);
        if (i < 2) dot(x, 61 - x / 2, 1);
    }
    for (int i = 0; i < 6; i++) {
        int h = 68 + (i * 13) % 14;
        for (int y = h; y < 96; y++)
            cv[y] |= 63u << (6 * i);
        for (int y = h + 3; y < 92; y += 5)
            for (int x = i * 6 + 1; x < i * 6 + 5; x += 3)
                if ((x + y) % 4) line(x, y, x, y + 1, 0);
    }
    for (int j = -2; j <= 2; j++)
        draw(cat, 6 + j, 69, 0);
    draw(cat, 6, 69, 1);
    cv[93] = 0;
    cv[94] = ~0u;
    cv[96] = ~0u;
    for (int i = 0; i < 4; i++) {
        int x = i * 9;
        line(x, 98, x, 101, 1);
        line(x, 101, x + 3, 103, 1);
        line(x + 3, 103, x + 6, 103, 1);
        line(x + 6, 103, x + 8, 101, 1);
    }
    for (int i = 0; i < 27; i++) {
        int x = 21 + wave(2 * f - 2 * i, 2 + i / 6) + wave(i * 4, 3);
        int y = 91 + i;
        line(x - 3, y, x + 3, y, 0);
        line(x - 1, y, x + 1, y, 1);
        if (i % 6 == 4) dot(x, y, 0);
    }
}
