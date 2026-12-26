uint32_t *step(int left, int right, int rest) {
    if (!rest) {
        for (int i = 0; i < 128; i++)
            cv[i] = 0;
        render(left, right);
    }
    return cv;
}
#ifndef __wasm__
int main(void) {
    for (int i = 0; i < 160; i++) {
        int hit  = i < 36 ? i % 10 == 0 : i < 106 && i % 3 == 0;
        int side = (i / 3 + i / 10) % 2;
        step(hit && !side, hit && side, 0);
        fwrite(cv, sizeof cv, 1, stdout);
    }
    uint32_t last[128];
    memcpy(last, cv, sizeof cv);
    assert(!memcmp(last, step(1, 1, 1), sizeof cv));
    for (int i = 0; i < 5000; i++)
        step(i % 4, i % 5, 0);
}
#endif
