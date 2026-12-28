// Now playing on the left screen. See now_playing.h for the protocol.
#include "now_playing.h"
#include "song_dance.h"
#include <string.h>

typedef struct {
    uint8_t  bits[NP_MAX_BYTES];
    uint16_t width;
    uint8_t  height, col_bytes;
} np_strip_t;

static np_strip_t strips[2];
static bool       ready        = false; // a complete track is loaded
static bool       card_pending = false; // a new track arrived; sweep it when you're typing
static bool       card_on      = false;
static uint32_t   card_start   = 0;
static uint32_t   last_msg     = 0; // heartbeat
static bool       heard        = false;
static uint32_t   ticker_ms    = 0; // ticker clock; stops while you're idle
static uint32_t   last_draw    = 0;
static bool       song_on      = false; // the helper has said where in the song we are
static uint32_t   song_id      = 0;
static uint32_t   song_zero    = 0; // when the song was at 0:00, on our clock
static bool       held         = false; // the music paused...
static uint32_t   held_at      = 0, held_ms = 0; // ...then, and this far into the song

static uint32_t u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

void np_receive(const uint8_t *msg, uint8_t *reply, uint32_t now) {
    memset(reply, 0, 32);
    reply[0] = msg[0];
    last_msg = now, heard = true;
    switch (msg[0]) {
        case NP_PING:
            reply[1] = 'N', reply[2] = 'P', reply[3] = NP_PROTOCOL;
            reply[4] = now & 0xFF, reply[5] = now >> 8 & 0xFF, reply[6] = now >> 16 & 0xFF, reply[7] = now >> 24 & 0xFF;
            return;
        case NP_BEGIN: {
            uint8_t  kind = msg[1], h = msg[4];
            uint16_t w    = (uint16_t)(msg[2] | msg[3] << 8);
            uint8_t  cb   = (uint8_t)((h + 7) / 8);
            if (kind > NP_TICKER || h == 0 || h > 24 || (uint32_t)w * cb > NP_MAX_BYTES) break;
            ready = card_on = card_pending = false; // the old track is gone; WPM until the new one is in
            memset(strips[kind].bits, 0, sizeof(strips[kind].bits));
            strips[kind].width = w, strips[kind].height = h, strips[kind].col_bytes = cb;
            return;
        }
        case NP_DATA: {
            uint8_t  kind = msg[1], n = msg[4];
            uint16_t off  = (uint16_t)(msg[2] | msg[3] << 8);
            if (kind > NP_TICKER || n > 27 || off + n > NP_MAX_BYTES) break;
            memcpy(strips[kind].bits + off, msg + 5, n);
            return;
        }
        case NP_SHOW:
            if (!strips[NP_CARD].width || !strips[NP_TICKER].width) break;
            ready = card_pending = true, card_on = false, ticker_ms = 0;
            return;
        case NP_CLEAR:
            if (song_on) held = true, held_at = now, held_ms = now - song_zero;
            ready = card_on = card_pending = song_on = false;
            return;
        case NP_POSITION: {
            uint32_t id = u32(msg + 6), zero = now - u32(msg + 2);
            int32_t  err = (int32_t)(zero - song_zero);
            held = false;
            if (!msg[1]) song_on = false;
            else if (!song_on || id != song_id || err > 300 || err < -300) song_on = true, song_id = id, song_zero = zero; // new song, or moved within it
            else if (err > 10 || err < -10) song_zero += (uint32_t)(err / 2); // ease out small differences, so it doesn't twitch
            reply[2] = song_dance_find(id) != 0;
            return;
        }
    }
    reply[1] = 1; // bad message
}

bool np_song(uint32_t now, uint32_t *id, uint32_t *ms) {
    if (!song_on || now - last_msg > NP_TIMEOUT_MS) return song_on = false; // the helper is gone
    *id = song_id, *ms = now - song_zero;
    return true;
}

bool np_held(uint32_t now, uint32_t *id, uint32_t *ms) {
    if (!held || now - held_at > NP_HOLD_MS) return held = false;
    *id = song_id, *ms = held_ms;
    return true;
}

void np_replay(void) {
    if (ready) card_pending = true, card_on = false; // starts on the next frame (the tap counts as typing)
}

static void set_px(uint8_t *buf, int r, int c) { // upright -> panel (the left screen is sideways)
    if (r < 0 || r > 127 || c < 0 || c > 31) return;
    int x = 127 - r, y = c;
    buf[(y / 8) * 128 + x] |= (uint8_t)(1 << (y % 8));
}

static bool strip_px(const np_strip_t *s, int x, int y) {
    return x >= 0 && x < s->width && y < s->height && (s->bits[x * s->col_bytes + y / 8] >> (y % 8) & 1);
}

static const char note[5][5] = {"..##", "..#.", "..#.", "###.", "##.."}; // a tiny ♪

uint8_t np_draw(uint8_t *buf, uint32_t now, bool idle) {
    uint32_t dt = now - last_draw;
    last_draw   = now;
    if (heard && now - last_msg > NP_TIMEOUT_MS) ready = card_on = card_pending = false, heard = false;
    if (!ready) return NP_OFF;

    if (card_pending && !idle) card_pending = false, card_on = true, card_start = now;
    if (card_on) {
        const np_strip_t *s = &strips[NP_CARD];
        int               t = (int)((now - card_start) * NP_CARD_PX_PER_S / 1000);
        if (t >= s->width + 128) {
            card_on = false;
        } else {
            memset(buf, 0, 512);
            for (int r = 0; r < 128; r++) {
                int x = t - 1 - r; // turned 180 degrees: enters at the top, reads bottom to top
                if (x < 0 || x >= s->width) continue;
                for (int y = 0; y < s->height; y++)
                    if (strip_px(s, x, y)) set_px(buf, r, 3 + y); // letter tops face left
            }
            for (int r = 0; r < 128; r += 2) set_px(buf, r, 30);
            return NP_DRAWING_CARD;
        }
    }

    if (!idle) ticker_ms += dt; // holds still while you're away, so the screen can time out
    const np_strip_t *s = &strips[NP_TICKER];
    int               L = s->width + 16, off = (int)((ticker_ms * NP_TICKER_PX_PER_S / 1000) % (uint32_t)L);
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 4; j++)
            if (note[i][j] == '#') set_px(buf, 2 + i, 8 + j);
    for (int c = 14; c <= 30; c += 2) set_px(buf, 4, c);
    for (int c = 0; c < 23; c++) {
        int x = (off + c) % L;
        for (int y = 0; y < s->height && y < 16; y++)
            if (strip_px(s, x, y)) set_px(buf, 12 + y, 8 + c);
    }
    return NP_DRAWING_TICKER;
}

#ifndef NP_DESKTOP // QMK side: Raw HID in, reply out
#    include QMK_KEYBOARD_H
#    include "raw_hid.h"

void raw_hid_receive(uint8_t *data, uint8_t length) {
    uint8_t msg[32] = {0}, reply[32];
    memcpy(msg, data, length < 32 ? length : 32);
    np_receive(msg, reply, timer_read32());
    raw_hid_send(reply, length < 32 ? length : 32);
}
#endif
