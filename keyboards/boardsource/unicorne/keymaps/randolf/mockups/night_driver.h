int main(void) {
    uint32_t first[128];
    for (int i = 0; i <= 160; i++) {
        memset(cv, 0, sizeof cv);
        render(i * 50);
        if (!i) memcpy(first, cv, sizeof cv);
        if (i == 160)
            assert(!memcmp(first, cv, sizeof cv));
        else
            fwrite(cv, sizeof cv, 1, stdout);
    }
}
