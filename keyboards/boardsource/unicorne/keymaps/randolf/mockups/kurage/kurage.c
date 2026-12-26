static void render(uint32_t t_ms) {
    int f = t_ms / 50;
    for (int i = 0; i < 28; i++) {
        int x = (i * 13 + wave(f + i * 23, 2)) & 31;
        int y = (i * 47 + 480 - (i % 3 + 1) * f) % 160 - 16;
        if (i % 5)
            dot(x, y, 1);
        else {
            dot(x - 1, y, 1);
            dot(x + 1, y, 1);
            dot(x, y - 1, 1);
            dot(x, y + 1, 1);
        }
    }
    static const uint32_t *const bells[] = {bell0, bell1, bell2, bell3, bell4, bell5};
    int                          k       = (5 + wave(f * 2, 5)) / 2;
    int                          cx = 15 + wave(f, 2), top = 29 - wave(2 * f - 25, 10) - wave(f, 6);
    for (int y = top; y <= top + 15 + k; y++)
        cv[y] &= ~(0x1ffffffu << (cx - 12));
    stamp(bells[k], 24, cx - 14, top, 1);
    for (int j = -2; j <= 2; j++) {
        int prev = cx + j * (6 - (k + 1) / 2);
        int len  = 66 - j * j * 8;
        for (int i = 0; i < len; i++) {
            int y = top + 14 + k + i;
            int x = cx + j * 4 + wave(2 * f - 2 * i, i / 16) + wave(3 * f - 4 * i + j * 14, 2);
            if (i < 12) x = (x * i + (cx + j * (6 - (k + 1) / 2)) * (12 - i)) / 12;
            line(prev, y, x, y, 1);
            if ((j == 1 || j == -1) && i < len - 6 && wave(4 * f - 6 * i, 4) > -2) dot(x + 1, y, 1);
            prev = x;
        }
    }
}
