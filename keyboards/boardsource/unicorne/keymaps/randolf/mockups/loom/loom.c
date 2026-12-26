static void render(int left, int right) {
    static uint32_t cloth[130];
    static int      phase, from, x = 8, target = 8, age = 4, pending;
    static int      init;
    for (int n = init ? 0 : -18; n < left + right; n++) {
        int dir = n < 0 ? ((n + 18) / 2 % 2 ? 1 : -1) : (n < left ? -1 : 1);
        from    = x;
        target  = dir > 0 ? 17 : 0;
        age     = 0;
        for (int i = 129; i >= 6; i--)
            cloth[i] = cloth[i - 6];
        for (int j = 5; j >= 0; j--) {
            uint32_t bits = 0;
            phase         = (phase + dir + 12) % 12;
            for (int c = 0; c < 14; c++) {
                int p = (c + phase) % 12;
                if (p == 0 || p == 1 || p == 5) bits |= (1u << (2 + c)) | (1u << (29 - c));
            }
            cloth[j] = bits;
        }
        pending += 6;
        if (pending > 24) pending = 24;
    }
    if (!init) {
        init    = 1;
        pending = 0;
        x       = 8;
        target  = 8;
        age     = 4;
    }
    pending -= (pending + 2) / 3;
    for (int i = 0; i < 106; i++) {
        cv[22 + i] = cloth[i + pending];
        if (i % 4 != 3) {
            dot(0, 22 + i, 1);
            dot(31, 22 + i, 1);
        }
    }
    line(0, 20, 31, 20, 1);
    for (int i = 1; i < 32; i += 3)
        line(i, 0, i, 18, 1);
    if (age < 4) {
        age++;
        x = from + (target - from) * age * (8 - age) / 16;
    }
    for (int i = 4; i < 15; i++)
        for (int j = x - 1; j < x + 16; j++)
            dot(j, i, 0);
    draw(shuttle, x, 6, 1);
    line(x + 7, 13, 15, 18, 1);
}
