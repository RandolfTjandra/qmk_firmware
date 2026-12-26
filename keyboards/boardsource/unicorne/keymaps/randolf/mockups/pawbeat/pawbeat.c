static void render(int left, int right) {
    static int age[2] = {10, 10}, f;
    static int notes[2][8], pos[2];
    f          = (f + 1) % 160;
    int hit[2] = {left, right};
    int y      = 74 + (left || right ? 2 : wave(f * 2, 1));
    draw(cat, 2, y, 1);
    for (int h = 0; h < 2; h++) {
        if (hit[h]) {
            if (notes[h][(pos[h] + 7) % 8] <= 22) notes[h][pos[h]++ % 8] = 25;
            age[h] = 0;

            pos[h] %= 8;
        }
        for (int j = 0; j < 8; j++) {
            int a = notes[h][j];
            if (a) {
                draw(note, 4 + 16 * h + wave(a * 5 + h * 80, 3), a * 3 - 10, 1);
                notes[h][j]--;
            }
        }
        int x = 10 + h * 11;
        if (age[h] < 3 || f < 4) {
            line(x - 2, y + 13, x, y + 11, 0);
            line(x, y + 11, x + 2, y + 13, 0);
        } else {
            line(x, y + 11, x, y + 13, 0);
            line(x - 1, y + 11, x - 1, y + 13, 0);
        }
        x = 7 + 17 * h;
        draw(drum, x - 7, 105 + (age[h] == 0), 1);
        int py = age[h] < 5 ? 105 - age[h] * 2 : 97;
        line(x - 3, py - 3, x + 3, py - 3, 0);
        line(x - 3, py + 3, x + 3, py + 3, 0);
        for (int j = -2; j <= 2; j++) {
            int w = j * j == 4 ? 2 : 3;
            line(x - w - 1, py + j, x + w + 1, py + j, 0);
            line(x - w, py + j, x + w, py + j, 1);
        }
        if (age[h] < 10) age[h]++;
    }
}
