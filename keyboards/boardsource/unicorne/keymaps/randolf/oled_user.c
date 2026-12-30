// Left (master) screen: layer number + title (images from lib/oled.h, made by
// tools/gen_layers.py) with a scrolling WPM graph above and held-modifier icons underneath.
// Right (secondary) screen: one of eight idle screens (idle_screens.c: living Chiikawa, echo,
// train sign, synthwave, neon, katakana rain, hanko, typing-reactive) with a cyberpunk glitch
// effect. Typing "ran" swaps it to an "ID card" screen (QR code to GitHub). The idle screen
// changes every half hour, or when you type "kai".
// At power-on both screens first play the 開 gate animation for Kai (kai_boot.c), then
// dissolve into their normal content.
#include QMK_KEYBOARD_H
#include "lib/oled.h"
#include "randolf_logo_katakana.h"
#include "randolf_idcard.h"
#include "glitch.h"
#include "mod_icons.h"
#include "wpm_graph.h"
#include "now_playing.h"
#include "kai_boot.h"
#include "idle_screens.h"
#include "transactions.h"
#include "layer_anim.h"
#include "song_dance.h"

#ifndef GLITCH_IDLE_MS
#    define GLITCH_IDLE_MS 60000 // screens animate this long after your last key, then hold still so they can time out
#endif

// Puts a finished picture on this half's screen. A keyboard with another kind of screen has its own version.
__attribute__((weak)) void screen_send(const uint8_t *buf, bool left) {
    oled_write_raw((const char *)buf, GLITCH_BUF_SIZE);
}

// A keyboard can have screens of its own, numbered from IDLE_SCREENS up. screen_own draws one (raw gets a 32x128
// version, for the dissolves) and says if it did; it's called every frame. screen_send_own puts it on the screen.
__attribute__((weak)) bool screen_own(uint8_t screen, const idle_in_t *in, uint8_t *raw) {
    return false;
}
__attribute__((weak)) void screen_send_own(void) {}

static bool draw_idle(uint8_t screen, const idle_in_t *in, uint8_t *raw) {
    idle_render(screen, in, raw);
    return screen_own(screen, in, raw);
}

// Plays the boot animation into buf for the first few seconds after the screen starts.
// Returns false (and leaves buf alone) once it's over.
static bool boot_frame(uint8_t *buf, const uint8_t *dest, uint32_t now, bool flipped) {
    static uint32_t start;
    static bool     started = false, done = false;
    if (done) return false;
    if (!started) {
        start   = now;
        started = true;
    }
    if (kai_boot_render(buf, dest, now - start, flipped)) return true;
    done = true;
    return false;
}

static const char *const layer_imgs[] = {layer0_img, layer1_img, layer2_img, layer3_img, layer4_img};

#ifndef WPM_SAMPLE_MS
#    define WPM_SAMPLE_MS 1000 // graph scrolls one column per sample (23 columns = ~23 s of history)
#endif

#ifndef WPM_GRAPH_HIDE_MS
#    define WPM_GRAPH_HIDE_MS 30000 // the graph disappears after this long without typing (its baseline and guide don't move, so they'd burn in)
#endif

#ifndef SWAP_TRANSITION_MS
#    define SWAP_TRANSITION_MS 700
#endif

#ifndef LAYER_GLITCH_MS
#    define LAYER_GLITCH_MS 150 // glitch burst length when the layer changes
#endif

#ifdef DANCE_SIDE_LEFT
// This half's side of a dance that's on both screens, instead of everything else while its song plays. False if there's none.
static uint8_t dance_now(uint32_t now, int32_t *ms);
static bool    dance_held;
#    if __has_include(<own_dances.h>)
static bool left_own = false; // it's one of this keyboard's own, so screen_send_own has all of it
static bool two_sides(uint8_t screen);
#    else
#        define two_sides(screen) true
#    endif
static bool    left_dance(uint8_t *src, uint32_t now) {
    static uint8_t  frame[GLITCH_BUF_SIZE];
    static uint32_t start = 0;
    static bool     on    = false;
    int32_t         ms;
    uint8_t         screen = dance_now(now, &ms);
    if (screen == IDLE_SCREENS || !two_sides(screen)) return on = false; // (the others are for the right screen only)
    if (!on) on = true, start = now;
    idle_in_t in = {.t = now - start, .now = now, .song = true, .song_ms = ms};
#    if __has_include(<own_dances.h>)
    left_own = draw_idle(screen, &in, frame);
#    else
    idle_render(screen, &in, frame);
#    endif
    for (int i = 0; i < GLITCH_BUF_SIZE; i++) { // this screen is mounted the other way round
        uint8_t b = frame[GLITCH_BUF_SIZE - 1 - i];
        b      = (uint8_t)(b >> 4 | b << 4);
        b      = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
        src[i] = (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
    }
    return true;
}
#endif

static void render_master(void) {
    static uint8_t src[GLITCH_BUF_SIZE], out[GLITCH_BUF_SIZE];
    static uint8_t  last_layer  = 0;
    static uint32_t last_sample = 0;
    uint32_t        now         = timer_read32();

    if (now - last_sample >= WPM_SAMPLE_MS) {
        last_sample = now;
        wpm_graph_push(get_current_wpm());
    }

    uint8_t layer = get_highest_layer(layer_state);
    if (layer >= sizeof(layer_imgs) / sizeof(layer_imgs[0])) layer = 0;
    memcpy(src, layer_imgs[layer], sizeof(src));

    // Now playing (now_playing.c) takes the WPM graph's place while music plays, and sweeps
    // a new track's title over the whole screen first.
    bool dance = false;
#ifdef DANCE_SIDE_LEFT
    static bool    was_dance = false;
    static uint8_t last[GLITCH_BUF_SIZE]; // the frame before, and a copy that stays while it dissolves
    static uint8_t snap[GLITCH_BUF_SIZE];
    dance = left_dance(src, now);
#endif
    uint8_t np = dance ? NP_DRAWING_CARD : np_draw(src, now, last_input_activity_elapsed() >= GLITCH_IDLE_MS); // (a dance has the whole screen, like the title's sweep)
    if (np == NP_OFF && last_input_activity_elapsed() < WPM_GRAPH_HIDE_MS) wpm_graph_draw(src); // back with your next key

    if (np != NP_DRAWING_CARD) {
        uint8_t mods = get_mods() | get_oneshot_mods();
        mod_icons_draw(src, mods & MOD_MASK_CTRL, mods & MOD_MASK_ALT, mods & MOD_MASK_SHIFT, mods & MOD_MASK_GUI);
        // Idle on main: the number and title take turns animating (layer_anim.c), so they
        // don't sit still long enough to burn in. Stops before the screen times out.
        static bool lanim_ready = false;
        if (!lanim_ready) lanim_init(layer_imgs), lanim_ready = true;
        lanim_draw(src, layer, last_input_activity_elapsed(), now);
    }

    // Left screen is mounted the other way round: upright (r, c) = panel (127 - r, c).
    if (boot_frame(out, src, now, true)) {
        last_layer = layer; // no layer-change glitch for whatever layer we booted into
        screen_send(out, true);
        return;
    }

#ifdef DANCE_SIDE_LEFT
    if (dance != was_dance) {
        was_dance = dance;
        memcpy(snap, last, sizeof(snap));
        glitch_transition(now, SWAP_TRANSITION_MS, snap);
    }
    memcpy(last, src, sizeof(last));
#endif
    if (layer != last_layer) {
        last_layer = layer;
        if (!dance) glitch_burst(now, LAYER_GLITCH_MS);
    }
    // Each half runs its own copy of the glitch engine; here it only fires on layer changes.
    glitch_render(out, src, now, false);
#if defined(DANCE_SIDE_LEFT) && __has_include(<own_dances.h>)
    if (dance && left_own && !glitch_active()) {
        screen_send_own();
        return;
    }
#endif
    if (!glitch_active()) memcpy(out, src, sizeof(out));
    screen_send(out, true); // only changed bytes get sent to the screen
}

// Right screen: one of the idle screens (idle_screens.c), swapping (through a streak dissolve)
// to the ID card when you type "ran". The idle screen changes every so often (idle_rotation.h), or on "kai".
#define RIGHT_ALT ((const uint8_t *)randolf_idcard)

#ifndef SWAP_ALT_MS
#    define SWAP_ALT_MS 8000, 15000 // time on the ID card before it goes back by itself (min, max)
#endif

static uint8_t idle_screen = 0; // the left half decides (idle_order); synced to the right half

// ---- left half: the timed change, "kai" and "ran" ----
static uint32_t idle_screen_since = 0;
static uint8_t  card_taps         = 0; // how many times "ran" was typed; sent to the right half

#include <idle_rotation.h> // which screens are in the rotation, and their order (edit there, or with the screen picker)

#ifndef IDLE_SCREEN_SECONDS
#    define IDLE_SCREEN_SECONDS 1800
#endif
#ifndef IDLE_SCREEN_MS
#    define IDLE_SCREEN_MS (IDLE_SCREEN_SECONDS * 1000UL) // time until the next idle screen; 0 = only on "kai"
#endif

#ifndef IDLE_COUNT
#    define IDLE_COUNT IDLE_SCREENS // more on a keyboard with screens of its own
#endif

static uint8_t idle_pos = 0; // where we are in idle_order

// ---- a dance in time with its song (song_dance.h): takes over the right screen while the song plays ----
static bool dance_skipped = false; // "kai" was typed during the dance: leave it until the song is next started
static uint8_t dance_over = 0xFF; // the dance that has just played to its end with its song
static bool dance_held    = false; // the music is paused and the dance stands still (only when it's on both screens)

#if __has_include(<own_dances.h>) // a keyboard with dances of its own: they come before the shared ones
#    include <own_dances.h>
#endif

static uint8_t dance_screen(const song_dance_t *d) { // the song's screen that's built in
    for (int i = 0; i < 2; i++)
        if (idle_screen_on[d->screens[i]]) return d->screens[i];
    return IDLE_SCREENS; // none
}

#if defined(DANCE_SIDE_LEFT) && defined(OWN_DANCES)
static bool two_sides(uint8_t screen) { // has a side for each half
#    define IS_IT(id) || screen == id
    return false IDLE_TWO(IS_IT) OWN_TWO(IS_IT);
}
#endif

static const song_dance_t *dance_find(uint32_t id) {
#ifdef OWN_DANCES
    for (unsigned i = 0; i < sizeof(own_dances) / sizeof(*own_dances); i++)
        if (id && own_dances[i].id == id && dance_screen(&own_dances[i]) != IDLE_SCREENS) return &own_dances[i];
#endif
    return song_dance_find(id);
}

#define DANCE_END_MS 3000 // music that stops this close to the dance's end has finished, not paused

// How long a dance is, in ms. The clip knows (it says when it's on its last frame), so it's looked up there, once per song.
static int32_t dance_length(uint8_t screen, uint32_t now) {
    static uint8_t of = 0xFF, frame[GLITCH_BUF_SIZE];
    static int32_t length;
    if (screen == of) return length;
    int32_t lo = 0, hi = 65535 * 50; // still going at lo; over at hi, which no clip gets to
    while (hi - lo > 1) {
        int32_t   mid = lo + (hi - lo) / 2;
        idle_in_t in  = {.t = now, .now = now, .song = true, .song_ms = mid};
        draw_idle(screen, &in, frame);
        if (idle_playing) lo = mid;
        else hi = mid;
    }
    of = screen;
    return length = hi + 50; // (its last frame is there for 50 ms too)
}

// The screen to dance on and how far into the dance the music is; IDLE_SCREENS if no dance should be showing.
static uint8_t dance_now(uint32_t now, int32_t *ms) {
    static uint32_t last_id = 0, last_ms = 0;
    uint32_t        id, song_ms;
    dance_held = false;
    if (!np_song(now, &id, &song_ms)) {
#ifdef DANCE_SIDE_LEFT
        const song_dance_t *was = last_id && !dance_skipped && np_held(now, &id, &song_ms) ? dance_find(id) : 0;
        if (was && two_sides(dance_screen(was))) {
            *ms = (int32_t)song_ms - was->first_ms;
            if (*ms >= dance_length(dance_screen(was), now) - DANCE_END_MS) { // the song is over: nothing to wait for
                dance_over = dance_screen(was);
                return IDLE_SCREENS;
            }
            dance_held = true;
            return dance_screen(was);
        }
#endif
        last_id = 0, dance_skipped = false;
        return IDLE_SCREENS;
    }
    if (id != last_id || song_ms + 5000 < last_ms) dance_skipped = false; // another song, or this one again
    last_id = id, last_ms = song_ms;
    const song_dance_t *d = dance_find(id);
    if (!d || dance_skipped) return IDLE_SCREENS;
    *ms            = (int32_t)song_ms - d->first_ms;
    uint8_t screen = dance_screen(d);
    if (screen != IDLE_SCREENS && *ms >= dance_length(screen, now)) { // it has played: the usual screens, even if the song goes on a little
        dance_over = screen;
        return IDLE_SCREENS;
    }
    return screen;
}

static bool is_dance(uint8_t screen) {
#define OR_IT(id) || screen == id
#ifndef OWN_MEGA
#    define OWN_MEGA(X)
#endif
    return false IDLE_MEGA(OR_IT) OWN_MEGA(OR_IT);
}

static void next_idle_screen(void) {
    for (int i = 0; i < IDLE_COUNT; i++) { // the next one in idle_order that's switched on
        idle_pos    = (idle_pos + 1) % IDLE_COUNT;
        idle_screen = idle_order[idle_pos] % IDLE_COUNT;
        if (idle_screen_on[idle_screen]) break;
    }
    idle_screen_since = timer_read32();
}

// Typed words. "kai" (at the start of a word) skips to the next screen. "ran" (as a whole
// word, so "range" and "random" don't count) shows the ID card on the right screen.
// Only taps count, so holding the home-row mods on A and K doesn't type anything here.
static void word_track(uint16_t keycode, keyrecord_t *record) {
    static uint8_t word_len = 0;
    static char    last[3];
    if (IS_QK_MOD_TAP(keycode) || IS_QK_LAYER_TAP(keycode)) {
        if (record->tap.count == 0) return; // held as a modifier / layer
        keycode = IS_QK_MOD_TAP(keycode) ? QK_MOD_TAP_GET_TAP_KEYCODE(keycode) : QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);
    }
    if (IS_MODIFIER_KEYCODE(keycode) || IS_QK_MOMENTARY(keycode)) return; // shift etc. don't break a word
    if (keycode < KC_A || keycode > KC_Z) { // space, punctuation, enter, backspace...
        if (keycode != KC_BSPC && word_len == 3 && last[0] == 'r' && last[1] == 'a' && last[2] == 'n') card_taps++;
        word_len = 0;
        return;
    }
    last[0] = last[1], last[1] = last[2], last[2] = (char)('a' + (keycode - KC_A));
    if (word_len < 255) word_len++;
    if (word_len == 3 && last[0] == 'k' && last[1] == 'a' && last[2] == 'i') {
        int32_t ms;
        if (dance_now(timer_read32(), &ms) != IDLE_SCREENS) dance_skipped = true; // back to the usual screen
        else next_idle_screen();
    }
}

// Double-tap EX (tap it twice quickly, nothing else in between) to replay the now-playing sweep.
// EX still works as a normal hold-for-layer key.
static void ex_double_tap(uint16_t keycode, keyrecord_t *record) {
    static uint16_t pressed_at, released_at;
    static bool     tapped = false; // EX was just tapped: pressed and let go quickly
    uint16_t        now    = record->event.time;
    if (keycode != MO(4)) {
        if (record->event.pressed) tapped = false;
        return;
    }
    if (record->event.pressed) {
        if (tapped && TIMER_DIFF_16(now, released_at) < TAPPING_TERM) np_replay();
        tapped     = false;
        pressed_at = now;
    } else {
        tapped      = TIMER_DIFF_16(now, pressed_at) < TAPPING_TERM;
        released_at = now;
    }
}

// Key positions pressed, waiting to go to the right half (for its heatmap and stats screens).
static uint8_t key_q[16], key_qn = 0;

static void key_queue(keypos_t k) {
    if (k.row >= MATRIX_ROWS || k.col > 5 || key_qn >= sizeof(key_q)) return; // combos and the like have no key
    bool right = k.row >= MATRIX_ROWS / 2; // right half: its matrix columns run from the outside in
    key_q[key_qn++] = IDLE_KEY(right, k.row % (MATRIX_ROWS / 2), right ? 5 - k.col : k.col);
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (!is_keyboard_master()) return true;
    ex_double_tap(keycode, record);
    if (record->event.pressed) word_track(keycode, record), key_queue(record->event.key);
    return true;
}

// ---- syncing the screen number and "ran" count to the right half ----
static uint8_t card_req = 0, card_seen = 0; // right half: the latest "ran" count, and the one acted on
static uint8_t key_rx[32];                   // right half: key positions received, not yet passed on
static volatile uint8_t key_rx_n = 0;
static volatile bool     dance_on   = false; // right half: the dance is following the music
static volatile uint32_t dance_zero = 0;     // when the dance was at its first frame, on this half's clock
static volatile bool     dance_still = false; // right half: the music is paused...
static volatile int32_t  dance_at    = 0;     // ...this far into the dance
static volatile bool     dance_done  = false; // right half: the dance on it has played to its end at least once, without its song
static uint8_t           shown_screen;        // right half: what's on it

// What the left half sends: the screen, the "ran" count, whether a dance is on (2 = paused), how far in it is (ms, 4 bytes), and the keys.
enum { MSG_SCREEN, MSG_TAPS, MSG_DANCE, MSG_MS, MSG_NKEYS = MSG_MS + 4, MSG_KEYS };
_Static_assert(MSG_KEYS + sizeof(key_q) <= RPC_M2S_BUFFER_SIZE, "the message to the right half is too long");

// What the right half answers, if asked (1 byte): has the dance played through?
static void idle_screen_rpc(uint8_t in_len, const void *in, uint8_t out_len, void *out) {
    static bool first = true;
    const uint8_t *msg = in;
    if (in_len < MSG_KEYS) return;
    if (msg[MSG_DANCE]) {
        uint32_t ms;
        memcpy(&ms, msg + MSG_MS, 4);
        dance_at = (int32_t)ms;
        uint32_t zero = timer_read32() - ms;
        int32_t  off  = (int32_t)(zero - dance_zero);
        if (!dance_on || off > 10 || off < -10) dance_zero = zero; // (a few ms of travel time isn't worth a twitch)
    }
    dance_on    = msg[MSG_DANCE];
    dance_still = msg[MSG_DANCE] == 2;
    idle_screen = msg[MSG_SCREEN] % IDLE_COUNT;
    if (out_len) *(uint8_t *)out = dance_done && !dance_on && shown_screen == idle_screen;
    card_req    = msg[MSG_TAPS];
    for (uint8_t i = 0; i < msg[MSG_NKEYS] && MSG_KEYS + i < in_len; i++)
        if (key_rx_n < sizeof(key_rx)) key_rx[key_rx_n++] = msg[MSG_KEYS + i];
    if (first) card_seen = card_req; // don't show the card for "ran"s typed before this half started
    first = false;
}

void keyboard_post_init_user(void) {
    idle_screen = idle_order[0] % IDLE_COUNT;
    if (!idle_screen_on[idle_screen]) next_idle_screen(); // the first screen is switched off: use the next one
    transaction_register_rpc(RPC_ID_USER_IDLE_SCREEN, idle_screen_rpc);
}

void housekeeping_task_user(void) {
    if (!is_keyboard_master()) return;
    static uint32_t last_sync = 0;
    static uint8_t  synced = 0xFF, synced_taps = 0;
    // Not while nobody's typing: a change would wake the screen. It then comes with the first key.
    bool due = IDLE_SCREEN_MS && timer_elapsed32(idle_screen_since) >= IDLE_SCREEN_MS && last_input_activity_elapsed() < GLITCH_IDLE_MS;
    static uint8_t synced_dance = 0;
    int32_t     ms    = 0;
    uint8_t     on    = dance_now(timer_read32(), &ms);
    uint8_t     dance = on == IDLE_SCREENS ? 0 : dance_held ? 2 : 1;
    if (dance_over != 0xFF) {
        if (synced_dance && idle_screen == dance_over) next_idle_screen(); // not the same dance all over again
        dance_over = 0xFF;
    }
    bool        wait  = due && !dance && is_dance(idle_screen); // it may finish first: ask the right half whether it has
    if (due && !wait) next_idle_screen();
    uint8_t     show  = dance ? on : idle_screen;
    // send when something changes, and every few seconds anyway (in case the right half restarted, and to keep a dance in time)
    if (show != synced || dance != synced_dance || card_taps != synced_taps || key_qn || timer_elapsed32(last_sync) > (dance || wait ? 500 : 3000)) {
        uint8_t msg[MSG_KEYS + sizeof(key_q)] = {[MSG_SCREEN] = show, [MSG_TAPS] = card_taps, [MSG_DANCE] = dance, [MSG_NKEYS] = key_qn};
        memcpy(msg + MSG_MS, &ms, 4);
        memcpy(msg + MSG_KEYS, key_q, key_qn); // the keys pressed since the last send
        uint8_t done = 0;
        if (transaction_rpc_exec(RPC_ID_USER_IDLE_SCREEN, MSG_KEYS + key_qn, msg, wait ? 1 : 0, &done)) synced = show, synced_dance = dance, synced_taps = card_taps, key_qn = 0;
        if (wait && done) next_idle_screen();
        last_sync = timer_read32();
    }
}

// ---- right half ----
static void render_secondary(void) {
    static uint8_t  buf[GLITCH_BUF_SIZE];   // what goes to the screen
    static uint8_t  frame[GLITCH_BUF_SIZE]; // the idle screen's current frame
    static uint8_t  snap[GLITCH_BUF_SIZE];  // frozen copy of what a transition is leaving
    static bool     on_card = false, ready = false, card_from_win = false;
    static bool     was_playing = false;
    static uint32_t next_swap, screen_start, last_key;
    uint32_t        now = timer_read32();

    if (!ready) {
        idle_init((const uint8_t *)randolf_logo_katakana);
        idle_seed(now);
        shown_screen = idle_screen;
        screen_start = now;
        last_key     = last_input_activity_time();
    }
    uint32_t  idle = last_input_activity_elapsed();
    bool      key  = last_input_activity_time() != last_key;
    uint8_t   keys[sizeof(key_rx)], nkeys = key_rx_n; // take what the left half has sent (it adds as we read)
    memcpy(keys, key_rx, nkeys);
    key_rx_n = 0;
    bool      dance = dance_on; // music playing: keep dancing even if nobody's typing, and stay awake for it
                                // (without music, a dance that has started still plays to its end: idle_playing)
    idle_in_t in = {.t = now - screen_start, .idle = idle, .wpm = get_current_wpm(), .key = key, .rest = idle >= GLITCH_IDLE_MS && !dance && !idle_playing, .now = now, .nkeys = nkeys, .keys = keys,
                    .song = dance, .song_ms = dance_still ? dance_at : (int32_t)(now - dance_zero)};
    last_key       = last_input_activity_time();
    bool own = draw_idle(shown_screen, &in, frame);

    if (boot_frame(buf, frame, now, false)) { // upright (r, c) = panel (r, 31 - c)
        screen_send(buf, false);
        screen_start = now; // the idle screen starts once the boot animation is over
        return;
    }
    if (!ready) {
        memcpy(buf, frame, GLITCH_BUF_SIZE);
        glitch_seed(now ^ 0x5eed1234);
        next_swap = now;
        ready     = true;
    }

    bool active = !in.rest;
    if (!glitch_active()) {
        if (idle_screen != shown_screen) { // next idle screen (it was time, or "kai"): glitch into it
            memcpy(snap, on_card ? RIGHT_ALT : frame, GLITCH_BUF_SIZE);
            shown_screen = idle_screen;
            on_card = card_from_win = false;
            idle_seed(now); // so the random screens play out differently each time
            idle_resume(shown_screen); // pachinko starts on a fresh round
            screen_start = now;
            in.t         = 0;
            own = draw_idle(shown_screen, &in, frame);
            glitch_transition(now, SWAP_TRANSITION_MS, snap);
        } else {
            // The ID card shows when you type "ran", and after a pachinko 大当り (the board stays
            // frozen behind it). It goes back by itself after a while, when you type "ran" again,
            // or when you stop typing. Pachinko starts its next round once a win's card leaves.
            bool ran  = card_req != card_seen;
            card_seen = card_req;
            bool swap = false;
            if (on_card) {
                if (!active) next_swap = now; // going idle: head back before the screen times out
                swap = ran || (int32_t)(now - next_swap) >= 0;
            } else if (active) {
                card_from_win = idle_wants_card(shown_screen);
                swap          = ran || card_from_win;
            }
            if (swap) {
                memcpy(snap, on_card ? RIGHT_ALT : frame, GLITCH_BUF_SIZE);
                on_card = !on_card;
                if (!on_card && card_from_win) { // back from a win's card: next pachinko round
                    idle_resume(shown_screen);
                    own = draw_idle(shown_screen, &in, frame);
                }
                if (!on_card) card_from_win = false;
                glitch_transition(now, SWAP_TRANSITION_MS, snap);
                next_swap = now + SWAP_TRANSITION_MS + glitch_random(SWAP_ALT_MS);
            }
        }
    }
    if (!in.t || dance) dance_done = was_playing = false; // from the top, or with its song
    else {
        if (was_playing && !idle_playing) dance_done = true;
        was_playing = idle_playing;
    }
    const uint8_t *src = on_card ? RIGHT_ALT : frame;
    glitch_render(buf, src, now, active && !own && !(dance && dance_still)); // paused: stand still
    if (own && !on_card && !glitch_active()) {
        screen_send_own();
        return;
    }
    if (!glitch_active()) memcpy(buf, src, GLITCH_BUF_SIZE); // animated screens change every frame
    screen_send(buf, false);     // only changed bytes get sent to the screen
}

bool oled_task_user(void) {
    if (is_keyboard_master()) {
        render_master();
        return false;
    }

    render_secondary();
    return false;
}
