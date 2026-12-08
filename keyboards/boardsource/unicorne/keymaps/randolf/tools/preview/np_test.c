// Desktop test + preview for now_playing.c. Feeds it the helper's messages (a file of 32-byte
// packets made by np_preview.py), checks how it behaves, and writes preview frames.
//   cc -std=c11 -DNP_DESKTOP -I. tools/preview/np_test.c now_playing.c wpm_graph.c -o np_test
//   ./np_test track.bin layer_art.bin frames.bin
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "now_playing.h"
#include "wpm_graph.h"

static uint8_t pk[400][32], layer0_img[512];
static int     npk = 0, fails = 0;
#define CHECK(cond, what) \
    do { \
        if (!(cond)) printf("FAIL: %s\n", what), fails++; \
        else printf("ok:   %s\n", what); \
    } while (0)

static void feed(uint32_t now) { // the helper sending a track (each message is answered)
    uint8_t reply[32];
    for (int i = 0; i < npk; i++) {
        np_receive(pk[i], reply, now);
        if (pk[i][0] != NP_PING && reply[1] != 0) printf("message %d rejected\n", i), fails++;
    }
}
static void ping(uint32_t now) {
    uint8_t m[32] = {NP_PING}, r[32];
    np_receive(m, r, now);
}
static uint8_t frame(uint8_t *buf, uint32_t now, bool idle) { // like render_master
    memcpy(buf, layer0_img, 512);
    uint8_t np = np_draw(buf, now, idle);
    if (np == NP_OFF) wpm_graph_draw(buf);
    return np;
}

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb");
    npk     = (int)fread(pk, 32, 400, f);
    fclose(f);
    f = fopen(argv[2], "rb");
    fread(layer0_img, 1, 512, f);
    fclose(f);
    FILE   *out = fopen(argv[3], "wb");
    uint8_t buf[512], prev[512];
    uint32_t t = 1000;

    // 1. a new track: card sweeps, then the ticker; frames saved for the preview GIF
    feed(t);
    int card = 0, first_ticker = -1;
    for (int i = 0; i < 700; i++, t += 50) {
        if (i % 60 == 0) ping(t);
        uint8_t np = frame(buf, t, false);
        if (np == NP_DRAWING_CARD) card++;
        if (np == NP_DRAWING_TICKER && first_ticker < 0) first_ticker = i;
        fputc(np, out), fwrite(buf, 1, 512, out);
    }
    fclose(out);
    printf("card for %.1f s, then ticker\n", card * 0.05);
    CHECK(card > 0 && first_ticker == card, "card plays first, then the ticker");

    // 2. idle: the ticker holds still (so the OLED can time out)
    frame(prev, t, true), t += 50;
    int still = 1;
    for (int i = 0; i < 100; i++, t += 50) {
        frame(buf, t, true);
        if (memcmp(buf, prev, 512)) still = 0;
        if (i % 60 == 0) ping(t);
    }
    CHECK(still, "ticker holds still while idle");
    frame(buf, t, false), t += 50;
    frame(prev, t, false), t += 50;
    CHECK(memcmp(buf, prev, 512) != 0, "ticker moves again when typing resumes");

    // 3. a track that arrives while idle waits for you
    feed(t);
    int any_card = 0;
    for (int i = 0; i < 60; i++, t += 50) any_card |= frame(buf, t, true) == NP_DRAWING_CARD;
    ping(t);
    CHECK(!any_card, "no card while idle");
    CHECK(frame(buf, t, false) == NP_DRAWING_CARD, "card plays once you type");

    // 4. the card plays to the end (layer changes don't cut it short any more)
    t += 50;
    CHECK(frame(buf, t, false) == NP_DRAWING_CARD, "card keeps playing");

    // 4b. double-tap EX replays the sweep from the start
    for (int i = 0; i < 400; i++, t += 50) {
        if (i % 60 == 0) ping(t);
        frame(buf, t, false);
    }
    CHECK(frame(buf, t, false) == NP_DRAWING_TICKER, "ticker after the card");
    np_replay();
    t += 50;
    CHECK(frame(buf, t, false) == NP_DRAWING_CARD, "replay: the card plays again");
    for (int i = 0; i < 40; i++, t += 50) frame(buf, t, false);
    np_replay();
    t += 50;
    frame(buf, t, false);
    int blank = 1; // just restarted: only the first rows have entered, the bottom is empty
    for (int x = 0; x < 64; x++)
        for (int p = 0; p < 4; p++)
            if (buf[p * 128 + x] & (p == 3 ? 0x3F : 0xFF)) blank = 0; // ignore the dotted rail (col 30)
    CHECK(blank, "replay mid-sweep starts over from the top");

    // 5. clear (paused) goes back to the WPM graph
    uint8_t m[32] = {NP_CLEAR}, r[32];
    np_receive(m, r, t);
    CHECK(frame(buf, t, false) == NP_OFF, "clear: back to WPM");
    np_replay();
    CHECK(frame(buf, t, false) == NP_OFF, "replay with nothing playing does nothing");

    // 6. helper goes quiet: back to WPM after the timeout
    feed(t);
    for (int i = 0; i < 20; i++, t += 50) frame(buf, t, false);
    CHECK(frame(buf, t, false) != NP_OFF, "showing before the timeout");
    t += NP_TIMEOUT_MS + 100;
    CHECK(frame(buf, t, false) == NP_OFF, "no heartbeat for 10 s: back to WPM");

    // 7. bad messages are refused
    uint8_t big[32] = {NP_BEGIN, NP_CARD, 0x00, 0x08, 23}; // 2048 columns x 3 bytes: too big
    np_receive(big, r, t);
    CHECK(r[1] == 1, "oversized strip refused");
    uint8_t over[32] = {NP_DATA, NP_CARD, 0xFF, 0x0B, 27}; // offset 3071 + 27 > buffer
    np_receive(over, r, t);
    CHECK(r[1] == 1, "write past the buffer refused");

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
