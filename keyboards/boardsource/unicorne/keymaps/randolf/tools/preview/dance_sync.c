// Runs both halves' real code (two copies of the keymap, each with its own clock) through a song and checks the
// dance on the right screen stays with the music.  dance_sync <left.dylib> <right.dylib> <ref.dylib>
// With a fourth, <ref-left.dylib>, the dance has a side for each half and the left screen is checked too.
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include "qmk_stub.h"
#include "now_playing.h"
#include "song_dance.h"
#include "idle_screens.h"
#include "idle_rotation.h"

typedef struct {
    uint32_t *now, *last_key;
    uint8_t  *oled;
    rpc_fn   *handler, *other;
    bool     *master;
    void (*init)(void), (*house)(void), (*render)(uint8_t, const idle_in_t *, uint8_t *), (*recv)(const uint8_t *, uint8_t *, uint32_t);
    bool (*task)(void), (*key)(uint16_t, keyrecord_t *);
} half_t;
static half_t L, R, ref, refL;
static bool   two = false; // the dance is on both screens
static half_t load(const char *f) {
    void *h = dlopen(f, RTLD_NOW | RTLD_LOCAL);
    if (!h) printf("%s\n", dlerror()), exit(1);
    return (half_t){dlsym(h, "stub_now"), dlsym(h, "stub_last_key"), dlsym(h, "stub_oled"), dlsym(h, "stub_handler"), dlsym(h, "stub_other"), dlsym(h, "stub_master"),
                    dlsym(h, "keyboard_post_init_user"), dlsym(h, "housekeeping_task_user"), dlsym(h, "idle_render"), dlsym(h, "np_receive"), dlsym(h, "oled_task_user"), dlsym(h, "process_record_user")};
}
static int      fails = 0, mega = -1;
static uint32_t T = 0, next_draw = 0, next_msg = 0, draws = 0;
static double   song = -1; // ms into the song, what you hear; -1 = not playing
static uint32_t id;
static int      followed, first = 0; // first: ms into the song of the dance's first frame
static void check(bool ok, const char *what) { printf("%s %s\n", ok ? "ok:  " : "FAIL:", what); fails += !ok; }
static void msg(uint8_t *m) { uint8_t r[32]; L.recv(m, r, *L.now); if (m[0] == NP_POSITION) followed = r[2]; }
static void position(void) { // measured, then arrives up to 25 ms off
    uint32_t v = (uint32_t)(song + (rand() % 50) - 25 < 0 ? 0 : song + (rand() % 50) - 25);
    uint8_t  m[32] = {NP_POSITION, 1};
    memcpy(m + 2, &v, 4), memcpy(m + 6, &id, 4), msg(m);
}
static void stop(void) { uint8_t m[32] = {NP_CLEAR}; song = -1, msg(m); }
static void type(char c) {
    keyrecord_t k = {.event = {.key = {1, 1}, .pressed = true}};
    L.key(c == ' ' ? KC_SPC : KC_A + c - 'a', &k), *L.last_key = *L.now, *R.last_key = *R.now;
}
static bool same(const uint8_t *raw, bool left) { // is this what's on that screen, as you look at it?
    if (!left) return !memcmp(raw, R.oled, 512);
    for (int r = 0; r < 128; r++)
        for (int c = 0; c < 32; c++) { // the right screen's (r, c) is panel (r, 31 - c), the left one's (127 - r, c)
            int y = 31 - c, x = 127 - r;
            if ((raw[(y >> 3) * 128 + r] >> (y & 7) & 1) != (L.oled[(c >> 3) * 128 + x] >> (c & 7) & 1)) return false;
        }
    return true;
}
static int shown_on(bool left, int around) { // which dance frame is on this screen? (its nearest match; -1 = something else)
    static uint8_t raw[512];
    for (int d = 0; d < 60; d++)
        for (int s = -1; s <= 1; s += 2) {
            int f = around + d * s;
            if (f < 0 && around >= 0) continue;
            idle_in_t in = {.t = 50, .song = true, .song_ms = f * 50};
            (left ? refL : ref).render((uint8_t)mega, &in, raw);
            if (same(raw, left)) return f;
        }
    return -1;
}
static int shown(int around) { return shown_on(false, around); }
typedef struct { int frames, seen, worst, late, left, left_worst, apart; } stat_t;
static stat_t run(uint32_t ms, bool helper, bool measure) { // like the keyboard: loop every ms, draw every 50
    stat_t st = {0};
    for (uint32_t end = T + ms; T < end; T++) {
        if (T % 2) (*L.now)++, (*R.now)++; else (*L.now)++, (*R.now)++;
        if (T % 20000 == 0) (*R.now)++; // the right half's clock runs a little fast
        if (song >= 0) song += 1;
        if (helper && song >= 0 && T >= next_msg) position(), next_msg = T + 3000;
        L.house();
        if (T >= next_draw) {
            next_draw = T + 50 + rand() % 4;
            L.task(), R.task(), draws++;
            if (measure) {
                int want = (int)((song - first) / 50), f;
                st.frames++;
                if ((f = shown(want)) >= 0) { st.seen++; if (abs(f - want) > st.worst) st.worst = abs(f - want); if (abs(f - want) > 1) st.late++; }
                int l = two ? shown_on(true, want) : -1;
                if (l >= 0) { st.left++; if (abs(l - want) > st.left_worst) st.left_worst = abs(l - want); if (f >= 0 && abs(l - f) > st.apart) st.apart = abs(l - f); }
            }
        }
    }
    return st;
}
static void in_time(stat_t s, const char *what) {
    printf("      %d of %d frames recognised (the rest are under a glitch), at most %d frame(s) off\n", s.seen, s.frames, s.worst);
    if (two) printf("      left screen: %d recognised, at most %d off; the two screens at most %d apart\n", s.left, s.left_worst, s.apart);
    check(s.seen > s.frames * 6 / 10 && s.worst <= 1 && (!two || (s.left > s.frames * 6 / 10 && s.left_worst <= 1 && s.apart <= 1)), what);
}
static bool helper_gone = false;
static bool dancing(void) {
    int n = 0, l = 0;
    for (int i = 0; i < 40; i++) {
        int f = (int)((song < 0 ? 0 : song - first) / 50);
        run(50, song >= 0 && !helper_gone, false), n += shown(f) >= 0, l += two && shown_on(true, f) >= 0;
    }
    if (two && (n > 10) != (l > 10)) check(false, "both screens dance, or neither");
    return n > 10;
}
// Draws since `draws` was last 0 until the right screen stops moving; -1 = it was still going after 4 more minutes.
static int until_still(bool typing) {
    static uint8_t was[512];
    int same = 0;
    for (int i = 0; i < 2400; i++) {
        memcpy(was, R.oled, 512), run(100, false, false);
        if (typing && i % 10 == 0) type('b');
        if ((same = memcmp(was, R.oled, 512) ? 0 : same + 1) >= 20) return (int)draws - 2 * same;
    }
    return -1;
}

int main(int c, char **v) {
    L = load(v[1]), R = load(v[2]), ref = load(v[3]);
    if (c > 4) refL = load(v[4]), two = true;
#define PICK(x) if (idle_screen_on[x]) mega = x;
    IDLE_MEGA(PICK)
    if (mega < 0) return printf("no mega screen is on\n"), 1;
    static uint8_t logo[512];
    void (*ini)(const uint8_t *) = dlsym(dlopen(v[3], RTLD_NOW), "idle_init"); ini(logo);
    *L.master = true, *R.master = false, *L.now = 1000, *R.now = 777, *L.last_key = 1000, *R.last_key = 777;
    R.init(), *L.other = *R.handler, L.init();
    for (unsigned i = sizeof(song_dances) / sizeof(*song_dances); i--;)
        if (song_dances[i].screens[0] == mega || song_dances[i].screens[1] == mega) id = song_dances[i].id, first = song_dances[i].first_ms;
    run(12000, false, false);
    check(!dancing(), "no dance before the song");
    song = 0, position(), next_msg = T + 700;
    run(1200, true, false); // the glitch into it
    in_time(run(150000, true, true), "in time from the start, with nobody typing for 2.5 minutes");
    check(followed == 1, "the keyboard asks to be kept up to date");
    song = 100000; position(); run(300, true, false);
    in_time(run(20000, true, true), "in time after jumping back in the song");
    song += 170; run(12000, true, false);
    in_time(run(10000, true, true), "small slips are caught up");
    if (two) {
        int at = (int)((song - first) / 50);
        stop(), run(1500, false, false);
        int l = shown_on(true, at), r = shown(at);
        printf("      paused at frame %d: left %d, right %d\n", at, l, r);
        check(l >= 0 && l == r && abs(l - at) <= 1, "pausing stops both screens on the same frame");
        bool still = true;
        for (int i = 0; i < 200; i++) run(100, false, false), still = still && shown_on(true, l) == l && shown(r) == r;
        check(still, "and they stand still for 20 s");
        song = 150000, position(), run(300, true, false);
        in_time(run(5000, true, true), "resuming goes on from there");
        stop(), run(30000, false, false);
        bool gone = true;
        for (int i = 0; i < 20; i++) run(100, false, false), gone = gone && shown_on(true, 2970) < 0 && shown(2970) < 0;
        check(gone, "a longer pause goes back to the usual screens");
        song = 60000, position(), run(1500, true, false), type(' '), type('k'), type('a'), type('i'), run(1500, true, false), stop(), run(1500, false, false);
        check(shown_on(true, 1200) < 0 && shown(1200) < 0, "pausing after \"kai\" doesn't bring the dance back");
    } else {
        stop(), run(1500, false, false);
        check(!dancing(), "pausing goes back to the usual screen");
    }
    song = 60000, position(), run(1500, true, false);
    in_time(run(10000, true, true), "in time when resumed in the middle");
    type(' '), type('k'), type('a'), type('i'), run(1500, true, false);
    check(!dancing(), "\"kai\" leaves the dance");
    run(20000, true, false), check(!dancing(), "and it stays away for the rest of the song");
    song = 0, position(), run(first + 1500, true, false); // its first frame may be a while into the song
    in_time(run(5000, true, true), "the song starting again brings it back");
    id ^= 1, song = 20000, position(), run(1500, true, false);
    check(!dancing() && !followed, "another song: usual screen");
    id ^= 1, song = 30000, position(), run(3000, true, false), check(dancing(), "back to the song");
    helper_gone = true, run(12000, false, false), check(!dancing(), "helper gone for 10 s: usual screen");
    int frames = mega == IDLE_LIKETHAT ? 3404 : mega == IDLE_DDD ? 4096 : mega == IDLE_LOVEOPTIONS ? 3830 : mega == IDLE_ABRACADABRA ? 3664 : 3760, at = 0, n = 0;
    // the end of the song: straight to the usual screens
    helper_gone = false, song = first + frames * 50 - 9000, position(), run(2000, true, false);
    in_time(run(6000, true, true), "in time up to the end");
    run(2500, true, false), check(shown(frames - 1) < 0 && !(two && shown_on(true, frames - 1) >= 0), "the dance is over, the song isn't quite: usual screen");
    stop(), run(1000, false, false), check(shown(frames - 1) < 0 && !(two && shown_on(true, frames - 1) >= 0), "and it doesn't come back when the song ends");
    song = first + frames * 50 - 5000, position(), run(3500, true, false), check(shown((int)((song - first) / 50)) >= 0, "(near the end again)");
    stop(), run(1500, false, false), check(shown(frames - 31) < 0 && shown(frames - 30) < 0 && !(two && shown_on(true, frames - 30) >= 0), "a song that ends just before its dance does: usual screen, no 25 s of a still picture");
    song = 0, position(), run(first + 1500, true, false), in_time(run(5000, true, true), "playing it again starts the dance again");
    // without music: "kai" to the dance, then don't touch it
    stop(), run(30000, false, false);
    for (; !idle_screen_on[idle_order[at]]; at++) {}
    for (; idle_order[at] != mega; at = (at + 1) % IDLE_SCREENS) if (idle_screen_on[idle_order[(at + 1) % IDLE_SCREENS]]) n++;
    for (int i = 0; i < n; i++) type(' '), type('k'), type('a'), type('i'), run(1500, false, false);
    draws = 0, run(64000, false, false), n = 0;
    for (int i = 0; i < 20; i++) run(50, false, false), n += shown((int)draws + 28) >= 0; // (some may be under a glitch)
    check(n > 5, "no music, nobody typing for a minute: still dancing");
    if (two) check(shown_on(true, (int)draws + 28) < 0, "without music only the right screen dances");
    n = until_still(false), check(n > frames - 60 && n < frames + 5, "it plays to the end, then stops there");
    uint8_t end[512]; memcpy(end, R.oled, 512), run(60000, false, false), check(!memcmp(end, R.oled, 512), "and holds still, so the screen can switch off");
    type('b'), draws = 0, run(3000, false, false), check(shown((int)draws) >= 0, "a key starts it from the top");
    n = until_still(true), check(n < 0, "it repeats while you type");
    n = until_still(false), check(n > 0 && shown(frames - 1) == frames - 1, "and stops at the end of that round when you don't");
    helper_gone = false, id = song_dances[mega == IDLE_LIKETHAT ? 0 : 3].id, song = 30000, position(), run(1500, true, false), check(!dancing(), "a song whose dance isn't switched on: usual screen");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
